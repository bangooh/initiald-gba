#undef route
static void selectCourse19(void){
    level19=mode19==STREET?(int)loop27:0;pick19=0;rainMode=0;draft.night=0;
    if(mode19==CHALLENGE){
        enemy19=30;
        level19=starsAt(slot19);
        BuntaRow choice=buntaPick(slot19,level19);
        draft.night=choice.night;rainMode=choice.wet && choice.route<16;
        switchRoute(choice.route);
    }else{
        int route=2*courseOrder19[slot19];
        draft.night=route>=16||route==8;
        switchRoute(route);
    }
}
static void selectRival19(void){
    int course=courseOrder19[slot19];
    enemy19=legendId(course,pick19);
    const LegendRow *row=legends+enemy19;
    rainMode=row->route<16 && legendWet(enemy19,cleared19);
    draft.night=row->night;
    switchRoute(row->route);
}
static int startRace19(void){
    commitDraft();best=(int)draft.best;
    manual=draft.gearbox==1;plusMode=draft.gearbox==2;
    stage=draft.section;night=draft.night;frontView=draft.front;
    played=0;debug=0;
    return 1;
}
static void nextCourse19(void){
    // Native renderBuntaVisit returns to Course even below 4000 PTS.
    // buntaOK() still gates a new session at the mode selector.
    if(mode19==STREET){
        int course=courseOrder19[slot19];
        if(rival.win>0){
            int next=-1;
            for(int step=1;step<=9;step++){
                int n=legendChoices(course,openMask27());
                for(int i=1;i<=n;i++){
                    int idx=(pick19+i)%n;
                    if(!(cleared19&(1u<<legendId(course,idx)))){next=idx;break;}
                }
                if(next>=0)break;
                slot19=cyclePick(slot19,1,9);course=courseOrder19[slot19];pick19=-1;
            }
            if(next<0){selectCourse19();page=UI_COURSE;return;}
            pick19=next;
        }
        selectRival19();page=UI_RIVAL;
    }else{
        if(mode19==CHALLENGE)selectCourse19();
        page=UI_COURSE;
    }
}
#define route shared.road
