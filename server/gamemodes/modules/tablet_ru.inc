#include "tablet_ru_strings.inc"
#define RU_TABLET_HOME 6311
#define RU_TABLET_PREFS 6312
#define RU_TABLET_JOURNAL 6313

stock OpenRussianTablet(p) {
    if(!Healthy || !Auth[p] || !Spawned[p]) return 0;
    TerminalClose(p);
    InteractionReset(p);
    return ShowPlayerDialog(p,RU_TABLET_HOME,DIALOG_STYLE_LIST,RuTitle,RuHome,RuOpen,RuClose);
}

stock SetInterfaceMode(p,bool:graphics) {
    HudProbeClear(p);HudEnableAfter[p]=0;
    if(RichInterface[p]==graphics) return 1;
    TerminalClose(p);
    HudDestroy(p);
    RichInterface[p]=graphics;
    if(Auth[p] && Spawned[p]) HudCreate(p);
    return 1;
}

stock TabletOpen(p) {
    return TerminalShow(p);
}

stock TabletRussianResponse(p,dialogid,response,listitem) {
    if(dialogid<RU_TABLET_HOME || dialogid>RU_TABLET_JOURNAL) return 0;
    if(!Healthy || !Auth[p] || !Spawned[p]) return 1;
    if(dialogid==RU_TABLET_HOME) {
        if(!response) return 1;
        switch(listitem) {
            case 0:TabletRoute(p);
            case 1:TerminalShow(p,1);
            case 2:TerminalShow(p,TABLET_MAP_PAGE);
            case 3:TerminalShow(p,6);
            case 4:TerminalShow(p,3);
            case 5: {
                new chapter[60],body[240];
                if(LWStoryPhase<6) {
                    format(chapter,sizeof chapter,RuChapter,LWStoryPhase+1);
                    format(body,sizeof body,"%s\n%s",chapter,RuObjectives[LWStoryPhase]);
                } else format(body,sizeof body,"%s",RuObjectives[6]);
                ShowPlayerDialog(p,RU_TABLET_JOURNAL,DIALOG_STYLE_MSGBOX,RuJournalTitle,body,RuRoute,RuBack);
            }
            case 6:TerminalShow(p,23);
            case 7:ShowPlayerDialog(p,RU_TABLET_PREFS,DIALOG_STYLE_LIST,RuPrefTitle,RuPrefs,RuOpen,RuBack);
        }
    }
    else if(dialogid==RU_TABLET_PREFS) {
        if(!response) return OpenRussianTablet(p);
        if(listitem>=0 && listitem<=2) {
            HudSetPreference(p,listitem);
            return OpenRussianTablet(p);
        }
        if(listitem==4) HudSetRussian(p,false);
        TerminalShow(p,TABLET_PREF_PAGE);
    }
    else if(response) TabletRoute(p);
    else OpenRussianTablet(p);
    return 1;
}
