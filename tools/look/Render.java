// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.graphics.*;
import java.util.Random;
import static org.glassyass.launcher.Look.*;

final class Home {
    Look look;
    final Textures textures=new Textures();
    float density;
}
public final class Render {
    public static void main(String[] args) {
        Home h=new Home();
        Random rng=new Random(74);
        Bitmap a=Bitmap.createBitmap(320,160,Bitmap.Config.ARGB_8888);
        Bitmap b=a.copy(Bitmap.Config.ARGB_8888,true);
        Canvas left=new Canvas(a),right=new Canvas(b);
        int n=0;
        h.textures.images.put(42,Bitmap.createBitmap(new int[]{0x56778899,0xffabcdef},2,1,Bitmap.Config.ARGB_8888));
        for(float density:new float[]{1f,1.625f,2f,3.5f}) {
            h.density=density;
            for(int i=0;i<finishes.length;i++) for(int j=0;j<patterns.length;j++) {
                Look l=Look.preset(j%7);
                int area=j%surfaces.length;
                l.finish(area,i);
                for(int k:new int[]{TINT,END,EDGE,LIGHT,PIGMENT})
                    if(j%4!=1) l.set(area,k,rng.nextInt()|0xff000000);
                l.set(area,PATTERN,j); l.set(area,PHOTO,42);
                l.set(area,GRAIN,j==0?3:1+j*9);
                l.set(area,SHINE,j==0?0:rng.nextInt(101));
                l.set(area,OPACITY,j%4==0?0:rng.nextInt(101));
                l.set(area,STROKE,rng.nextInt(51));
                l.set(area,ANGLE,j%2==0?j*25:rng.nextInt(361));
                l.set(area,CURVE,rng.nextInt(101));
                Coating after=new Coating(h,l,area);
                Original before=new Original(h,l,area);
                for(int pass=0;pass<3;pass++) {
                    float w=pass==0?293.125f:151,hgt=pass==0?128.25f:40,rad=pass==2?56.5f:29;
                    int bg=pass==1?0:0xffe9e2cd;
                    a.eraseColor(bg); b.eraseColor(bg);
                    before.draw(left,6.5f,3.25f,w,hgt,rad); after.draw(right,6.5f,3.25f,w,hgt,rad);
                    if(!a.sameAs(b)) throw new AssertionError("Mode "+i+" texture "+j+" density "+density+" pass "+pass);
                    n++;
                }
            }
        }
        System.out.println(n+" exact ARGB comparisons passed across all finishes and patterns");
    }
}
