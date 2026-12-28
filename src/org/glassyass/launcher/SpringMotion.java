// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import android.view.Choreographer;
import android.view.MotionEvent;
import android.view.View;

// The UI thread owns the view and one persistent position/velocity/target.
// Retarget the record in place, including down/up events in the same vsync.
final class SpringMotion implements Choreographer.FrameCallback, View.OnAttachStateChangeListener {
    static { System.loadLibrary("glassyass"); }
    static final int CRISP=0, SHEET=1, BOUNCY=2;
    static native boolean step(double[] state,int preset,long now,long last);
    static native boolean scroll(double[] state,int action,int input,int extent,int limit,
                                 boolean elastic,long now,long last);

    private static native void curve(float[] samples);
    private static final float[] samples=new float[129];
    static { curve(samples); }
    static final android.view.animation.Interpolator TIMING=t -> {
        if (t>=1) return 1;
        if (t<=0) return 0;
        float at=t*128;
        int i=(int)at;
        return samples[i]+(samples[i+1]-samples[i])*(at-i);
    };

    interface Frame { void draw(float position); }
    private final double[] state=new double[3];
    private final int preset;
    private final View view;
    private final Frame frame;
    private long last;
    private boolean running;

    SpringMotion(View view,int preset,Frame frame) {
        this.view=view;
        this.preset=preset;
        this.frame=frame;
    }

    void to(double target) {
        state[2]=target;
        if (!Mini.motion(view.getContext())) {
            finish();
            return;
        }
        if (running || (state[0]==target && state[1]==0)) return;
        running=true;
        view.addOnAttachStateChangeListener(this);
        if (view.isAttachedToWindow()) onViewAttachedToWindow(view);
    }
    @Override public void onViewAttachedToWindow(View v) {
        last=System.nanoTime();
        Choreographer.getInstance().postFrameCallback(this);
    }
    @Override public void onViewDetachedFromWindow(View v) { finish(); }

    private void finish() {
        if (running) {
            running=false;
            Choreographer.getInstance().removeFrameCallback(this);
            view.removeOnAttachStateChangeListener(this);
        }
        state[0]=state[2];
        state[1]=0;
        frame.draw((float)state[0]);
    }

    @Override public void doFrame(long now) {
        if (!running) return;
        if (!view.isShown() || !ValueAnimator.areAnimatorsEnabled() || !step(state,preset,now,last)) {
            finish();
            return;
        }
        last=Math.max(last,now);
        frame.draw((float)state[0]);
        if (running) Choreographer.getInstance().postFrameCallback(this);
    }

    // Keep the caller's deadline. A reversal cancels the old completion,
    // while reduced motion applies both the final alpha and its action now.
    static void fade(View v,float alpha,long duration,Runnable end) {
        v.animate().cancel();
        if (!Mini.motion(v.getContext()) || duration<=0 || v.getAlpha()==alpha) {
            v.setAlpha(alpha);
            if (end!=null) end.run();
            return;
        }
        v.animate().alpha(alpha).setDuration(duration).setInterpolator(TIMING)
            .withEndAction(end).start();
    }

    static void enter(View v,float dx,float dy,float scale,int preset) {
        if (!Mini.motion(v.getContext())) return;
        Frame draw=t -> {
            v.setAlpha(Math.min(1,.15f+.85f*t));
            if (dx!=0) v.setTranslationX(dx*(1-t));
            if (dy!=0) v.setTranslationY(dy*(1-t));
            if (scale!=1) {
                v.setScaleX(scale+(1-scale)*t);
                v.setScaleY(v.getScaleX());
            }
        };
        draw.draw(0);
        new SpringMotion(v,preset,draw).to(1);
    }

    // Impulse toward an unchanged resting pose. Rapid repeats add velocity
    // without jumping the presentation scale or restarting a timer.
    void pulse() {
        state[1]=Math.min(5,state[1]+3.6);
        to(0);
    }

    // A new page replaces the previous one. Carry any outstanding velocity
    // into its approach instead of scheduling competing view animators.
    void displace(float pixels) {
        if (!Mini.motion(view.getContext())) { finish(); return; }
        state[0] = pixels;
        frame.draw(pixels);
        to(0);
    }

    static void sheet(View v) {
        enter(v,0,Mini.dp(v.getContext(),34),.97f,SHEET);
    }

    // For ordinary clickable buttons only. Android still handles clicks,
    // ripples, long presses, focus and parent interception.
    static void press(View v,float depth) {
        if (!Mini.motion(v.getContext())) return;
        SpringMotion spring=new SpringMotion(v,BOUNCY,t -> {
            v.setScaleX(1-depth*t);
            v.setScaleY(v.getScaleX());
        });
        v.setOnTouchListener((key,event) -> {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    if (!spring.running) spring.state[1]=14;
                    spring.to(1);
                    break;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    spring.to(0);
                    break;
            }
            return false;
        });
    }
}
