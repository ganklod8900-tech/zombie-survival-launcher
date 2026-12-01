#define HUD_PARTS 18
new PlayerText:SurvivalHUD[MAX_PLAYERS][HUD_PARTS];
new bool:HUDReady[MAX_PLAYERS];
new HudNoticeUntil[MAX_PLAYERS],HudNoticeText[MAX_PLAYERS][64];
stock HudPercent(Float:value) {
    new n=floatround(value);
    return n<0 ? 0:n>100 ? 100:n;
}
stock PlayerText:HudSprite(playerid,Float:x,Float:y,Float:w,Float:h,colour) {
    new PlayerText:t=CreatePlayerTextDraw(playerid,x,y,"LD_SPAC:white");
    PlayerTextDrawFont(playerid,t,TEXT_DRAW_FONT:4);
    PlayerTextDrawTextSize(playerid,t,w,h);
    PlayerTextDrawColour(playerid,t,colour);
    return t;
}
stock PlayerText:HudLabel(playerid,Float:x,Float:y,const text[],Float:size=0.18,bool:right=false) {
    new PlayerText:t=CreatePlayerTextDraw(playerid,x,y,text);
    PlayerTextDrawFont(playerid,t,TEXT_DRAW_FONT:1);
    PlayerTextDrawLetterSize(playerid,t,size,0.95);
    PlayerTextDrawColour(playerid,t,0xE8EEEFFF);
    PlayerTextDrawSetOutline(playerid,t,1);
    PlayerTextDrawSetShadow(playerid,t,0);
    PlayerTextDrawSetProportional(playerid,t,true);
    if(right) PlayerTextDrawAlignment(playerid,t,TEXT_DRAW_ALIGN:3);
    return t;
}
stock HudDestroy(playerid) {
    if(!HUDReady[playerid]) return 0;
    for(new i;i<HUD_PARTS;i++) PlayerTextDrawDestroy(playerid,SurvivalHUD[playerid][i]);
    HUDReady[playerid]=false;
    return 1;
}
new HudPreference[MAX_PLAYERS];
new bool:HudRussian[MAX_PLAYERS];
stock HudLoadPreference(p) {
    new q[144];
    HudPreference[p]=0;
    HudRussian[p]=false;
    format(q,sizeof q,"SELECT hud_mode,russian FROM lws_ui_preferences WHERE account_id=%d;",Account[p]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r) {FailClosed("HUD preference");return 0;}
    if(DB_GetRowCount(r)) {
        HudPreference[p]=DB_GetFieldInt(r,0);
        HudRussian[p]=DB_GetFieldInt(r,1)!=0;
    }
    DB_FreeResultSet(r);
    return 1;
}
stock HudSetPreference(p,mode) {
    if(mode<0 || mode>2 || !Healthy || !Auth[p]) return 0;
    new q[180];
    format(q,sizeof q,"INSERT INTO lws_ui_preferences VALUES(%d,%d,0) ON CONFLICT(account_id) DO UPDATE SET hud_mode=excluded.hud_mode;",Account[p],mode);
    if(!SQL(q)) return 0;
    HudPreference[p]=mode;
    HudDestroy(p);
    HudCreate(p);
    return 1;
}
stock HudSetRussian(p,bool:enabled) {
    if(!Healthy || !Auth[p]) return 0;
    new q[180];
    format(q,sizeof q,"INSERT INTO lws_ui_preferences VALUES(%d,0,%d) ON CONFLICT(account_id) DO UPDATE SET russian=excluded.russian;",Account[p],_:enabled);
    if(!SQL(q)) return 0;
    HudRussian[p]=enabled;
    return 1;
}
stock Float:HudScale(p) {
    return HudPreference[p]==1 ? 1.19 : 1.0;
}
stock PlayerText:HudStatusLabel(p,Float:x,Float:y,const text[],Float:size=0.19) {
    new Float:scale=HudScale(p);
    new PlayerText:t=HudLabel(p,628.0-x*scale,y,text,size*scale,true);
    PlayerTextDrawLetterSize(p,t,size*scale,0.95*scale);
    return t;
}
stock HudCreate(playerid) {
    if(HUDReady[playerid]) return 1;
    new Float:scale=HudScale(playerid);
    SurvivalHUD[playerid][0]=HudSprite(playerid,628.0-182.0*scale,324.0,182.0*scale,23.0,0x111B25DD);
    SurvivalHUD[playerid][1]=HudSprite(playerid,628.0-182.0*scale,324.0,2.0,23.0,0xE7B870FF);
    SurvivalHUD[playerid][2]=HudStatusLabel(playerid,9.0,328.0,"SURVIVOR");
    for(new row;row<3;row++) {
        new i=3+row*4;
        new Float:y=352.0+float(row)*18.0;
        SurvivalHUD[playerid][i]=HudStatusLabel(playerid,104.0,y," ",0.16);
        SurvivalHUD[playerid][i+1]=HudStatusLabel(playerid,8.0,y,"100",0.18);
        SurvivalHUD[playerid][i+2]=HudSprite(playerid,628.0-96.0*scale,y+12.0,88.0*scale,3.0,0x39444BFF);
        SurvivalHUD[playerid][i+3]=HudSprite(playerid,628.0-96.0*scale,y+12.0,88.0*scale,3.0,0xE7B870FF);
    }
    SurvivalHUD[playerid][15]=HudStatusLabel(playerid,8.0,408.0," ",0.18);
    SurvivalHUD[playerid][16]=HudStatusLabel(playerid,8.0,307.0," ",0.19);
    SurvivalHUD[playerid][17]=HudStatusLabel(playerid,8.0,289.0,"ALT - INTERACT",0.19);
    HUDReady[playerid]=true;
    HudUpdate(playerid);
    return 1;
}
stock HudNotice(playerid,const text[],seconds=6) {
    format(HudNoticeText[playerid],64,"%s",text);
    HudNoticeUntil[playerid]=gettime()+seconds;
    return 1;
}
stock HudUpdate(playerid) {
    if(!HUDReady[playerid] || IsTerminalOpen(playerid)) return 0;
    InteractionHint(playerid);
    new title[48],camp=PlayerCamp(playerid),colour=0xE8EEEFFF;
    if(DownUntil[playerid]>gettime()) {
        format(title,sizeof title,"DOWNED   %d SEC",DownUntil[playerid]-gettime());
        colour=0xFF8D83FF;
    }
    else if(camp>=0 && !IsCampProtected(playerid)) {
        format(title,sizeof title,"CAMP UNDER ATTACK");
        colour=0xFF8D83FF;
    }
    else if(HP[playerid]<30.0) {
        format(title,sizeof title,"CRITICAL HEALTH");
        colour=0xFF8D83FF;
    }
    else if(IsCampProtected(playerid)) {
        format(title,sizeof title,"SAFE AREA");
        colour=0xB5E6ACFF;
    }
    else format(title,sizeof title,"OUTSIDE SAFE AREA");
    PlayerTextDrawSetString(playerid,SurvivalHUD[playerid][2],title);
    PlayerTextDrawColour(playerid,SurvivalHUD[playerid][2],colour);
    for(new i;i<3;i++) PlayerTextDrawShow(playerid,SurvivalHUD[playerid][i]);

    new values[3],visibleRow;
    values[0]=HudPercent(Hunger[playerid]);
    values[1]=HudPercent(Thirst[playerid]);
    values[2]=HudPercent(Infection[playerid]);
    new const labels[][]={"FOOD","WATER","INFECTION"};
    for(new row;row<3;row++) {
        new i=3+row*4;
        new bool:visible=HudPreference[playerid]==2 || (row==2 ? values[row]>0 : values[row]<=35);
        if(!visible) {
            for(new part;part<4;part++) PlayerTextDrawHide(playerid,SurvivalHUD[playerid][i+part]);
            continue;
        }
        new Float:y=352.0+float(visibleRow++)*18.0,Float:scale=HudScale(playerid);
        new value[10];
        format(value,sizeof value,"%d%%",values[row]);
        PlayerTextDrawSetString(playerid,SurvivalHUD[playerid][i],labels[row]);
        PlayerTextDrawSetString(playerid,SurvivalHUD[playerid][i+1],value);
        new warning=(row==2 ? values[row]>=45 : values[row]<=15) ? 0xFF8D83FF : 0xE7B870FF;
        PlayerTextDrawSetPos(playerid,SurvivalHUD[playerid][i],628.0-104.0*scale,y);
        PlayerTextDrawSetPos(playerid,SurvivalHUD[playerid][i+1],628.0-8.0*scale,y);
        for(new part=2;part<4;part++) PlayerTextDrawSetPos(playerid,SurvivalHUD[playerid][i+part],628.0-96.0*scale,y+12.0);
        PlayerTextDrawColour(playerid,SurvivalHUD[playerid][i+3],warning);
        PlayerTextDrawTextSize(playerid,SurvivalHUD[playerid][i+3],88.0*scale*float(values[row])/100.0,3.0);
        for(new part;part<3;part++) PlayerTextDrawShow(playerid,SurvivalHUD[playerid][i+part]);
        if(values[row]) PlayerTextDrawShow(playerid,SurvivalHUD[playerid][i+3]);
        else PlayerTextDrawHide(playerid,SurvivalHUD[playerid][i+3]);
    }
    new flags[48];
    if(DownUntil[playerid]>gettime()) format(flags,sizeof flags,"TEAMMATE CAN REVIVE YOU");
    else if(Bleeding[playerid] && Fracture[playerid]) format(flags,sizeof flags,"BLEEDING   /   FRACTURE");
    else if(Bleeding[playerid]) format(flags,sizeof flags,"BLEEDING  /  USE BANDAGE");
    else if(Fracture[playerid]) format(flags,sizeof flags,"FRACTURE  /  USE SPLINT");
    if(flags[0]) {
        PlayerTextDrawSetString(playerid,SurvivalHUD[playerid][15],flags);
        PlayerTextDrawColour(playerid,SurvivalHUD[playerid][15],0xFF8D83FF);
        PlayerTextDrawShow(playerid,SurvivalHUD[playerid][15]);
    } else PlayerTextDrawHide(playerid,SurvivalHUD[playerid][15]);
    if(HudNoticeUntil[playerid]>gettime()) {
        PlayerTextDrawSetString(playerid,SurvivalHUD[playerid][16],HudNoticeText[playerid]);
        PlayerTextDrawShow(playerid,SurvivalHUD[playerid][16]);
    } else PlayerTextDrawHide(playerid,SurvivalHUD[playerid][16]);
    return 1;
}
stock ShowSurvivalHelp(playerid) {
    return ShowPlayerDialog(playerid,HELP_DIALOG,DIALOG_STYLE_LIST,"SURVIVOR GUIDE","SURVIVAL AND HEALTH\nCAMPS AND SUPPLIES\nVEHICLES AND KEYS\nTEAM AND RESCUE\nWORLD AND EXPEDITIONS","OPEN","CLOSE");
}
stock HelpDialogResponse(playerid,dialogid,response,listitem) {
    if(dialogid==HELP_PAGE_DIALOG) return 1;
    if(dialogid!=HELP_DIALOG) return 0;
    if(!response || !Auth[playerid]) return 1;
    new body[600];
    switch(listitem) {
        case 0:format(body,sizeof body,"/BAG - /USE FOOD|WATER|MEDKIT|BANDAGE|SPLINT\n/WOUNDS - /SKILLS - /RECIPES\n/CRAFT RECIPE - /SAVE\n\nThe small HUD shows needs and injuries.\nInfection requires a vaccine. /USE VACCINE");
        case 1:format(body,sizeof body,"/CAMPS - SELECT A CAMP TO MARK ON RADAR\n/CAMP - SHOP, MEDIC AND SERVICES\n/STASH PUT|TAKE ITEM COUNT\n/BUILD WOOD|METAL\n/GENERATOR BUILD|FUEL|TOGGLE\n/FACILITY BUILD BENCH\n\nCamp interiors are protected from infected.");
        case 2:format(body,sizeof body,"/LOCKPICK CRAFT - /BREAKIN - /KEYCRAFT\n/KEYS - /REKEY - /GARAGE - /TUNE\n/ENGINE - /LOCK - /REFUEL - /REPAIR - /CAR\n/CAROFFER PLAYER PRICE - /ACCEPTCAR\n/TRUNK PUT|TAKE ITEM COUNT\n\nBreaking in does not transfer ownership.");
        case 3:format(body,sizeof body,"/ROLE - /AID REVIVE|BANDAGE|CARRY|LOAD ID\n/AID DROP - /R MESSAGE\n\nWhen downed, ask a teammate for help.\nAfter 15 seconds /GIVEUP allows normal respawn.\nThe normal death cost still applies.\nRelogging does not reset the timer.");
        default:format(body,sizeof body,"/SITES - /SEARCH - /NAV\n/DISTRICT - /RADIO - /EVAC - /EVENT\n/LURE - /ALARM - /WORLD\n/UPGRADE RACK|RADIATOR|MUFFLER\n/BATTERY - /DROPBAG - /NOTE - /TRACES\n\nCamp icons stay visible on the map.");
    }
    return ShowPlayerDialog(playerid,HELP_PAGE_DIALOG,DIALOG_STYLE_MSGBOX,"SURVIVOR GUIDE",body,"CLOSE","");
}
