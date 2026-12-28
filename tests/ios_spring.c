// SPDX-License-Identifier: GPL-3.0-only
#include "scroll_motion.h"
#include <assert.h>
#include <stdio.h>
#include <limits.h>
#include "../examples/draggable_card.c"

static bool near(double a, double b) { return fabs(a-b)<1e-8; }

static void oscillator(void) {
    const int rates[]={30,60,90,120,144,240};
    for (int variant=0;variant<5;variant++) {
        double fraction=(double[]){1,.82,.65,1.7,0}[variant];
        ios_spring_params p=ios_spring_response(.41,fraction);
        ios_spring reference={};
        for (unsigned i=0;i<sizeof rates/sizeof *rates;i++) {
            ios_spring s={300,1170,20};
            for (int j=0;j<rates[i]/3;j++)
                assert(ios_spring_step(&s,p,1./rates[i]));
            if (!i) reference=s;
            assert(near(reference.position,s.position) && near(reference.velocity,s.velocity));
            double x=s.position,v=s.velocity;
            ios_spring_retarget(&s,700);
            assert(s.position==x && s.velocity==v);
            assert(ios_spring_step(&s,p,-1) && s.position==x && s.velocity==v);
            if (!fraction) continue;
            int budget=4*rates[i];
            while (ios_spring_step(&s,p,1./rates[i])) assert(--budget);
            assert(s.position==700 && s.velocity==0);
        }
    }
    ios_spring a={100,-80,500}, b=a;
    ios_spring_step(&a,SPRING_CRISP,8);
    ios_spring_step(&b,SPRING_CRISP,1./30);
    double remaining=exp(-20./30);
    assert(near(a.position,500+(-400-8080./30)*remaining));
    assert(a.position==b.position && a.velocity==b.velocity);
    ios_spring z={.position=.00009,.velocity=-.00009};
    assert(!ios_spring_step(&z,SPRING_SHEET,.001) && z.position==0 && z.velocity==0);
    assert(!ios_spring_step(nullptr,SPRING_CRISP,.01));
    assert(ios_spring_delta_ns(INT64_MAX,INT64_MIN)==1./30);
    assert(!ios_spring_delta_ns(4,7));
    assert(near(ios_spring_delta_ns(530,30),.0000005));
    assert(ios_spring_response(0,1).stiffness==SPRING_CRISP.stiffness);
    assert(ios_spring_response(.35,-1).stiffness==SPRING_CRISP.stiffness);
    ios_spring p={.target=1};
    bool overshot=false;
    for (int i=0;i<60;i++) {
        ios_spring_step(&p,SPRING_BOUNCY,1./60);
        if (p.position>1) overshot=true;
    }
    assert(overshot && p.position==1);
}
static void gesture(void) {
    card c={};
    card_grab(&c,20);
    card_move(&c,140,600);
    assert(c.y.position==120);
    card_release(&c,1300,600);
    assert(c.y.target==600 && card_frame(&c,.016));
    ios_spring_retarget(&c.y,0);
    assert(c.y.velocity>0);
    card_grab(&c,250);
    card_move(&c,-500,600);
    assert(!card_frame(&c,.03) && c.y.position<0 && c.y.position>-600);
    double y=c.y.position;
    card_grab(&c,700);
    card_move(&c,700,600);
    assert(near(c.y.position,y));
    assert(ios_spring_project(4,9,1)==4);
    assert(ios_spring_rubber(850,0,800,0)==800);
    for (int i=0;i<10000;i+=3) {
        double above=ios_spring_rubber(800+i,0,800,600);
        assert(above<1400 && above>=800);
        assert(near(800-above,ios_spring_rubber(-i,0,800,600)));
    }
}
static void scroll(void) {
    for (int hz=30;hz<=240;hz+=30) {
        for (int dir=-1;dir<=1;dir+=2) {
            for (int edge=0;edge<2;edge++) {
                scroll_motion m={.axis.position=500};
                assert(scroll_update(&m,SCROLL_RELEASE,dir*4000,0,800,1000,edge));
                bool beyond=false;
                int budget=hz*3;
                while (scroll_update(&m,SCROLL_TICK,0,1./hz,800,1000,edge)) {
                    assert(--budget);
                    if (m.axis.position<0 || m.axis.position>1000) beyond=true;
                }
                assert(beyond==!!edge && m.axis.velocity==0 && m.axis.position==(dir<0?0:1000));
            }
        }
        scroll_motion free={};
        assert(scroll_update(&free,SCROLL_RELEASE,1200,0,800,5000,true));
        for (int i=0;i<hz;i++) scroll_update(&free,SCROLL_TICK,0,1./hz,800,5000,true);
        assert(near(free.axis.position,1200*(1-pow(.998,1000))/(-1000*log(.998))));
        scroll_update(&free,SCROLL_MOVE,-1200,0,800,5000,true);
        double caught=free.axis.position;
        assert(caught<0 && caught>-400);
        scroll_update(&free,SCROLL_MOVE,0,0,800,5000,true);
        assert(near(caught,free.axis.position));
        assert(scroll_update(&free,SCROLL_RELEASE,0,0,800,5000,true));
        scroll_update(&free,SCROLL_TICK,0,1./hz,800,5000,true);
        assert(free.axis.position>caught && free.axis.position<0);
    }
}
int main(void) {
    oscillator();
    gesture();
    scroll();
    puts("Spring accuracy, interruption, projected release and edge recovery passed at 30–240 Hz");
}
