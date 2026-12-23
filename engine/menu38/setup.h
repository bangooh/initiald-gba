#ifndef TOUR_SETUP38_H
#define TOUR_SETUP38_H

// Selection timers are visit-local. Never store the arcade's temporary
// profile word 1176 on the cartridge. Cancel/re-entry starts a fresh visit.
typedef struct {int owner,left;} Setup38;
static int timedSetup38(int p){return p>=UI_MAKE&&p<=UI_NAME;}
static void enterSetup38(Setup38 *s,int next){
    if(s->owner==next)return;
    if(!timedSetup38(next))s->left=0;
    else if(next==UI_NAME)s->left=4879;
    else if(next==UI_TUNE)s->left=1679;
    else if(next==UI_CAR&&s->owner==UI_MAKE){
        // The maker owner guarantees a minimum selection interval.
        if(s->left<=879)s->left=879;
    }else if(next!=UI_GEAR||s->owner!=UI_CAR||!s->left)s->left=2479;
    s->owner=next;
}
static int setupHit38(Setup38 *s,int hit){
    if(!timedSetup38(s->owner))return hit;
    if(s->left>0)--s->left;
    if(s->left||(hit&B))return hit;
    // GBA Back keeps priority. The existing name handler erases one
    // character first. START emulates Native END without typing a glyph.
    if(s->owner==UI_NAME)return hit|START;
    if(s->owner==UI_TUNE&&draft.used&&(editCourse22==1||editCourse22==2)&&!(hit&(A|START))){
        // L opens a GBA-only manual editor. Do not reset a saved kit on
        // idle expiry. The regular stock Change Car prompt owns origin 4.
        int delta=!!(hit&(RIGHT|DOWN))-!!(hit&(LEFT|UP));
        int next=cyclePick(packagePick22,delta,tuneCount22(draft.model));
        Tune22 old=forModel22();
        if(next!=old.package){
            if(old.flags||old.step||old.level||old.mask||old.special||old.optional||old.cooldown)return B;
            for(int i=0;i<8;i++)if(old.parts[i])return B;
        }
    }
    // Let the normal page apply cursor changes before confirming. On Gear
    // the existing explicit L shortcut still opens the package selector.
    return hit|A;
}
static void setupDigits38(int left){
    int seconds=left/60;
    fillBox(168,3,34,17,NAVY);
    for(int j=seconds<10;j<2;j++){
        int digit=(j?seconds%10:seconds/10)+(seconds<=5?10:0);
#ifdef S31_PANEL
        const u16 *art=panelDigit31(digit);
#else
        const u16 *art=modeArt19+240*216+225*digit;
#endif
        int at=seconds<10?178:170+j*15;
        for(int y=0;y<15;y++)for(int x=0;x<15;x++){
            u16 ink=*art++;
            if(!(ink&0x8000))screen[(y+4)*240+at+x]=ink;
        }
    }
}
#endif
