// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.lang.reflect.Method;
import java.util.Arrays;
import java.util.Random;
import static org.glassyass.launcher.Look.*;

// Exercise both directions of the JNI batches, including holes in saved looks.
final class GlassTest {
    private static void styles() throws Exception {
        Method plan=GlassPane.class.getDeclaredMethod("planStyle",int[].class,int.class,int.class,
            float.class,float.class,boolean.class,boolean.class,boolean.class,boolean.class,
            int.class,boolean.class,int.class,int.class,int.class);
        plan.setAccessible(true);
        int[] out=new int[5];
        Random random=new Random(673);
        float[] depths={0,-0f,.1f,Math.nextUp(.1f),.2f,Math.nextDown(.3f),.3f,Float.NaN};
        for(int i=0;i<8192;i++) {
            boolean cell=(i&1)!=0, folder=(i&2)!=0, source=(i&4)!=0, nav=(i&8)!=0, rim=(i&16)!=0;
            int scrim=(i&32)!=0?0x66000000:0, wallpaper=(i&64)!=0?0x40555555:0x33efefef;
            int color=random.nextInt(), x=random.nextInt(), y=random.nextInt(), size=random.nextInt(4096);
            float radius=random.nextFloat()*500, depth=depths[(i>>7)%depths.length];
            int paint=(int)plan.invoke(null,out,color,wallpaper,radius,depth,rim,source,folder,nav,scrim,cell,x,y,size);
            int fill=!rim || source || depth<=.1f || depth>=.3f || (color>>>24)>=190 ? color : wallpaper;
            boolean light=(fill>>>24)>=160 && ((fill>>16)&255)>195 && ((fill>>8)&255)>195;
            int expected=(light?1:0) | (!source&&!folder&&!cell ? (nav?2:6) : 0)
                | (rim && (folder||cell) ? 8 : 0) | ((folder?2:cell?3:0)<<4);
            assert paint==expected;
            assert out[0]==((i&31) | (scrim==0 && !folder?0:32) | (scrim!=0?64:0)
                | (scrim!=0 && rim?128:0) | (depth==0?256:0) | (light?512:0));
            assert out[1]==fill && out[2]==Float.floatToIntBits(cell?.25f*size:radius);
            assert out[3]==(cell?x+size:0) && out[4]==(cell?y+size:0);
        }
    }
    private static void samples() throws Exception {
        Method batch=Coating.class.getDeclaredMethod("compileSamples",int[].class,int.class,boolean.class,
            int[][].class,int[][].class,float.class,int.class,int[][].class,float[][].class);
        Method one=Coating.class.getDeclaredMethod("compile",int[].class,int.class,float.class,int[].class,float[].class);
        batch.setAccessible(true);
        one.setAccessible(true);
        int[][] styles=new int[7][], saved=new int[8][];
        for(int i=0;i<7;i++) styles[i]=Look.preset(i).v;
        for(int i=1;i<8;i+=2) saved[i]=Look.preset(i%7).v;
        for(int pass=0;pass<3;pass++) {
            Look base=Look.preset(3);
            base.finish(DOCK,DOTS);
            Look[] tiles=pass==2?base.textures(DOCK):null;
            int[][] plans=new int[27][];
            float[][] dims=new float[27][];
            batch.invoke(null,pass==0?null:base.v,DOCK,pass==2,styles,saved,2.75f,colors[SKY-INK],plans,dims);
            for(int i=0;i<27;i++) {
                int[] v;
                int area=DOCK;
                if(pass==0) {
                    v=i<7?styles[i]:i<15?saved[i-7]:null;
                    if(i<7) area=ALL;
                } else if(i<13 || pass==2) {
                    Look sample=base.copy();
                    if(i<13) sample.finish(area,i);
                    else sample=tiles[i-13];
                    v=sample.v;
                } else v=null;
                if(v==null) { assert plans[i]==null && dims[i]==null; continue; }
                int[] plan=new int[30];
                float[] dim=new float[22];
                one.invoke(null,v,area,2.75f,plan,dim);
                assert Arrays.equals(plan,Arrays.copyOf(plans[i],30));
                assert Arrays.equals(dim,Arrays.copyOf(dims[i],22));
                assert dims[i].length==(plan[12]==0?8:dim[6]!=0?22:12);
                if(plan[0]==DOTS) assert dim[0]==plan[11]*.5f && dim[1]==dim[0];
                int sky=v[SKY]==0?colors[SKY-INK]:v[SKY];
                assert plans[i][30]==((sky&0xffffff)|(v[WASH]*255/100<<24));
            }
        }
    }
    public static void main(String[] args) throws Exception {
        System.loadLibrary("glassyass");
        styles();
        samples();
        System.out.println("Glass pane roles, swatch rows and gallery holes passed");
    }
}
