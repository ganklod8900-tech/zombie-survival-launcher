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
stock HudCreate(playerid) {
    if(HUDReady[playerid]) return 1;
    SurvivalHUD[playerid][0]=HudSprite(playerid,438.0,330.0,190.0,104.0,0x111B25D9);
    SurvivalHUD[playerid][1]=HudSprite(playerid,438.0,330.0,2.0,104.0,0xB5E6ACFF);
    SurvivalHUD[playerid][2]=HudLabel(playerid,448.0,336.0,"SURVIVOR",0.21);
    new const labels[3][]={
        "FOOD","WATER","INFECTION"
    }
    ;
    new colours[3]={
        0xB5E6ACFF,0x75C6F2FF,0xDDAB66FF
    }
    ;
    for(new row;row<3;row++) {
        new i=3+row*4;
        new Float:y=354.0+float(row)*18.0;
        SurvivalHUD[playerid][i]=HudLabel(playerid,448.0,y,labels[row],0.16);
        SurvivalHUD[playerid][i+1]=HudLabel(playerid,618.0,y,"100",0.17,true);
        SurvivalHUD[playerid][i+2]=HudSprite(playerid,511.0,y+10.0,96.0,3.0,0x39444BFF);
        SurvivalHUD[playerid][i+3]=HudSprite(playerid,511.0,y+10.0,96.0,3.0,colours[row]);
    }
    SurvivalHUD[playerid][15]=HudLabel(playerid,448.0,414.0,"NO WOUNDS  M: MENU",0.16);
    SurvivalHUD[playerid][16]=HudLabel(playerid,448.0,311.0," ",0.18);
    SurvivalHUD[playerid][17]=HudLabel(playerid,448.0,294.0,"ALT - INTERACT",0.18);
    HUDReady[playerid]=true;
    for(new i;i<HUD_PARTS;i++) PlayerTextDrawShow(playerid,SurvivalHUD[playerid][i]);
    return 1;
}
stock HudNotice(playerid,const text[],seconds=6) {
    format(HudNoticeText[playerid],64,"%s",text);
    HudNoticeUntil[playerid]=gettime()+seconds;
}
stock HudUpdate(playerid) {
    if(!HUDReady[playerid] || IsTerminalOpen(playerid)) return 0;
    InteractionHint(playerid);
    new title[48],camp=PlayerCamp(playerid),colour=0xE8EEEFFF;
    if(DownUntil[playerid]>gettime()) {
        format(title,sizeof title,"DOWNED  %d SEC",DownUntil[playerid]-gettime());
        colour=0xFF8D83FF;
    }
    else if(camp>=0) {
        format(title,sizeof title,"%s - SAFE",CampNames[camp]);
        colour=0xB5E6ACFF;
    }
    else if(IsCampProtected(playerid)) format(title,sizeof title,"PLAYER REFUGE - SAFE");
    else format(title,sizeof title,"SURVIVOR - OUTSIDE CAMP");
    PlayerTextDrawSetString(playerid,SurvivalHUD[playerid][2],title);
    PlayerTextDrawColour(playerid,SurvivalHUD[playerid][2],colour);
    new values[3];
    values[0]=HudPercent(Hunger[playerid]);
    values[1]=HudPercent(Thirst[playerid]);
    values[2]=HudPercent(Infection[playerid]);
    for(new row;row<3;row++) {
        new i=3+row*4;
        new value[8];
        format(value,sizeof value,"%d",values[row]);
        PlayerTextDrawSetString(playerid,SurvivalHUD[playerid][i+1],value);
        if(values[row]==0) PlayerTextDrawHide(playerid,SurvivalHUD[playerid][i+3]);
        else {
            PlayerTextDrawTextSize(playerid,SurvivalHUD[playerid][i+3],96.0*float(values[row])/100.0,3.0);
            PlayerTextDrawShow(playerid,SurvivalHUD[playerid][i+3]);
        }
    }
    new flags[48];
    if(DownUntil[playerid]>gettime()) {
        if(DownUntil[playerid]-gettime()<=75) format(flags,sizeof flags,"/AID OR /GIVEUP TO RESPAWN");
        else format(flags,sizeof flags,"WAIT FOR A TEAMMATE");
    }
    else if(Bleeding[playerid] && Fracture[playerid]) format(flags,sizeof flags,"BLEEDING  -  FRACTURE");
    else if(Bleeding[playerid]) format(flags,sizeof flags,"BLEEDING  /USE BANDAGE");
    else if(Fracture[playerid]) format(flags,sizeof flags,"FRACTURE  /USE SPLINT");
    else format(flags,sizeof flags,"NO WOUNDS  M: MENU");
    PlayerTextDrawSetString(playerid,SurvivalHUD[playerid][15],flags);
    PlayerTextDrawColour(playerid,SurvivalHUD[playerid][15],Bleeding[playerid] || Fracture[playerid] || DownUntil[playerid] ? 0xFF8D83FF:0xC8D4DCFF);
    if(HudNoticeUntil[playerid]>gettime()) {
        PlayerTextDrawSetString(playerid,SurvivalHUD[playerid][16],HudNoticeText[playerid]);
        PlayerTextDrawShow(playerid,SurvivalHUD[playerid][16]);
    }
    else PlayerTextDrawHide(playerid,SurvivalHUD[playerid][16]);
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
