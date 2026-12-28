// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import android.content.Context;
import android.view.*;
import android.widget.*;

// Keep Android's drag detection, velocity tracker, focus, keyboard and
// accessibility paths. Replace only fling decay and edge displacement.
class SpringScroll extends ScrollView {
    private final Axis axis;
    SpringScroll(Context context) { this(context,true); }
    SpringScroll(Context context,boolean elastic) {
        super(context);
        axis=new Axis(this,false,elastic);
    }
    @Override public boolean onInterceptTouchEvent(MotionEvent e) {
        boolean brake=axis.catchFling(e);
        return super.onInterceptTouchEvent(e) || brake;
    }
    @Override public boolean onTouchEvent(MotionEvent e) {
        boolean handled=super.onTouchEvent(e);
        axis.release(e);
        return handled;
    }
    @Override protected boolean overScrollBy(int dx,int dy,int x,int y,int rx,int ry,
                                              int ox,int oy,boolean touch) {
        if (touch && axis.drag(y,dy,ry)) return false;
        return super.overScrollBy(dx,dy,x,y,rx,ry,ox,oy,touch);
    }
    @Override public void fling(int v) { if (!axis.fling(v)) super.fling(v); }
    @Override protected void onDetachedFromWindow() { axis.stop(); super.onDetachedFromWindow(); }

    static final class Row extends HorizontalScrollView {
        private final Axis axis;
        Row(Context context) { super(context); axis=new Axis(this,true,true); }
        @Override public boolean onInterceptTouchEvent(MotionEvent e) {
            boolean brake=axis.catchFling(e);
            return super.onInterceptTouchEvent(e) || brake;
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            boolean handled=super.onTouchEvent(e);
            axis.release(e);
            return handled;
        }
        @Override protected boolean overScrollBy(int dx,int dy,int x,int y,int rx,int ry,
                                                  int ox,int oy,boolean touch) {
            if (touch && axis.drag(x,dx,rx)) return false;
            return super.overScrollBy(dx,dy,x,y,rx,ry,ox,oy,touch);
        }
        @Override public void fling(int v) { if (!axis.fling(v)) super.fling(v); }
        @Override protected void onDetachedFromWindow() { axis.stop(); super.onDetachedFromWindow(); }
    }

    // ListView and GridView recycle rows and own their scroll offsets. Keep
    // their native recycling/accessibility intact and tune only their coast.
    static void tune(AbsListView list) {
        if (Mini.motion(list.getContext())) list.setFriction(ViewConfiguration.getScrollFriction()*.78f);
    }

    private static final class Axis implements Choreographer.FrameCallback {
        private static final int MOVE=0, RELEASE=1, TICK=2;
        final FrameLayout host;
        final boolean row, elastic;
        final double[] state=new double[4];
        boolean running, enabled;
        float shift;
        long last;
        int position, extent, limit;

        Axis(FrameLayout host,boolean row,boolean elastic) {
            this.host=host;
            this.row=row;
            this.elastic=elastic;
            enabled=Mini.motion(host.getContext());
            if (enabled) host.setOverScrollMode(OVER_SCROLL_NEVER);
        }
        private int cursor() { return row ? host.getScrollX() : host.getScrollY(); }
        private boolean measure() {
            View child=host.getChildAt(0);
            if (child==null) return false;
            extent=row ? host.getWidth()-host.getPaddingLeft()-host.getPaddingRight()
                       : host.getHeight()-host.getPaddingTop()-host.getPaddingBottom();
            FrameLayout.LayoutParams lp=(FrameLayout.LayoutParams)child.getLayoutParams();
            int content=row ? child.getWidth()+lp.leftMargin+lp.rightMargin
                            : child.getHeight()+lp.topMargin+lp.bottomMargin;
            limit=Math.max(0,content-extent);
            return extent>0;
        }
        boolean catchFling(MotionEvent e) {
            if (e.getActionMasked()!=MotionEvent.ACTION_DOWN) return false;
            boolean brake=running;
            if (running) pause();
            enabled=Mini.motion(host.getContext());
            if (!enabled) stop();
            return brake;
        }
        private void pause() {
            if (running) Choreographer.getInstance().removeFrameCallback(this);
            running=false;
        }
        void stop() {
            pause();
            if (shift!=0) shift(0);
        }
        private void shift(float value) {
            shift=value;
            View child=host.getChildAt(0);
            if (child==null) return;
            if (row) child.setTranslationX(value);
            else child.setTranslationY(value);
        }
        private void display() {
            position=Math.max(0,Math.min(limit,(int)Math.round(state[0])));
            if (cursor()!=position) host.scrollTo(row ? position : 0,row ? 0 : position);
            if (elastic) {
                float edge=(float)(state[0]<0 ? -state[0] : state[0]>limit ? limit-state[0] : 0);
                if (shift!=edge) shift(edge);
            }
        }
        boolean drag(int current,int delta,int range) {
            // Stay on Android's ordinary in-bounds drag path. Crossing the
            // edge, or dragging it back, is the only extra JNI work.
            if (!enabled || !elastic || (shift==0 && current+delta>=0 && current+delta<=range)
                || !measure()) return false;
            state[0]=current-shift;
            SpringMotion.scroll(state,MOVE,delta,extent,limit,true,0,0);
            display();
            return true;
        }
        void release(MotionEvent e) {
            int a=e.getActionMasked();
            if (!running && shift!=0 && (a==MotionEvent.ACTION_UP || a==MotionEvent.ACTION_CANCEL))
                fling(0);
        }
        boolean fling(int velocity) {
            if (!enabled || !ValueAnimator.areAnimatorsEnabled() || !measure()) {
                stop();
                return false;
            }
            pause();
            state[0]=cursor()-shift;
            running=SpringMotion.scroll(state,RELEASE,velocity,extent,limit,elastic,0,0);
            display();
            if (running) {
                last=System.nanoTime();
                Choreographer.getInstance().postFrameCallback(this);
            }
            return true;
        }
        @Override public void doFrame(long now) {
            if (!running) return;
            if (!host.isShown() || !ValueAnimator.areAnimatorsEnabled() || cursor()!=position || !measure()) {
                stop();
                return;
            }
            running=SpringMotion.scroll(state,TICK,0,extent,limit,elastic,now,last);
            last=Math.max(now,last);
            display();
            if (running) Choreographer.getInstance().postFrameCallback(this);
        }
    }
}
