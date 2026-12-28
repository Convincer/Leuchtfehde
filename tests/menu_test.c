#include "ui/menu.h"
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Line %d: %s\n",__LINE__,#x); return 1; } } while (0)

static int layout(int w,int h)
{
    LfGame g = {0};
    g.speed=6;
    LfProgress p=lf_new_progress(136);
    p.level=2;
    p.unlocked=INT32_MAX;
    LfMenu m={0};
    LfAction panels[]={UI_NONE,UI_MENU,UI_SETTINGS,UI_MODE,UI_HELP,UI_ORBS};
    for (unsigned i=0;i<sizeof panels/sizeof panels[0];++i)
        for (g.state=LF_READY;g.state<=LF_ENDED;++g.state)
            for (int flags=0;flags<16;++flags) {
                m.panel=panels[i];
                m.german=flags&1;
                m.preview=flags&8;
                g.won=flags&2;
                LfLayout l=lf_layout(&m,&g,&p,(LfAssets){0},w,h,flags&4);
                if (g.state==LF_ENDED && !m.panel && !(flags&4)) {
                    CHECK(!l.count && lf_hit(&l,w*.5f,h*.825f)==UI_NONE);
                    g.tick=g.won?100:167;
                    l=lf_layout(&m,&g,&p,(LfAssets){0},w,h,false);
                    CHECK(l.count==1 && l.items[0].action==(g.won?UI_NEXT:UI_RETRY));
                    g.tick=0;
                }
                CHECK(l.count && l.count<=16);
                for (unsigned k=0;k<l.count;++k) {
                    LfItem b=l.items[k];
                    if (m.german && b.action==UI_CLOSE && m.panel!=UI_MODE)
                        CHECK(!strcmp(b.text,"Schlie\xC3\x9F" "en"));
                    CHECK(b.text[0] && b.x>=0 && b.y>=0 && b.x+b.w<=w && b.y+b.h<=h);
                    CHECK(lf_hit(&l,b.x+b.w/2,b.y+b.h/2)==b.action);
                    CHECK(lf_hit(&l,b.x+b.w,b.y)==UI_NONE);
                    for (unsigned j=0;j<k;++j) {
                        LfItem a=l.items[j];
                        CHECK(a.x+a.w<=b.x || b.x+b.w<=a.x || a.y+a.h<=b.y || b.y+b.h<=a.y);
                    }
                }
            }
    return 0;
}

int main(void)
{
    CHECK(!layout(320,480) && !layout(405,720) && !layout(640,360) && !layout(1920,1080));
    return 0;
}
