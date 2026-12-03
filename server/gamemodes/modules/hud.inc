#define HUD_PARTS 26
new PlayerText:SurvivalHUD[MAX_PLAYERS][HUD_PARTS];
new bool:HUDReady[MAX_PLAYERS];
new HudNoticeUntil[MAX_PLAYERS],HudNoticeText[MAX_PLAYERS][160];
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
stock PlayerText:HudLabel(playerid,Float:x,Float:y,const text[],Float:size=0.18,bool:right=false,bool:tablet=false) {
    new payload[350];
    format(payload,sizeof payload,tablet?"!ZST!%s":"!ZSU!%s",text);
    new PlayerText:t=CreatePlayerTextDraw(playerid,x,y,payload);
    PlayerTextDrawFont(playerid,t,TEXT_DRAW_FONT:1);
    PlayerTextDrawLetterSize(playerid,t,size,0.95);
    PlayerTextDrawColour(playerid,t,0xE8EEEFFF);
    PlayerTextDrawSetOutline(playerid,t,1);
    PlayerTextDrawSetShadow(playerid,t,0);
    PlayerTextDrawSetProportional(playerid,t,true);
    if(right) PlayerTextDrawAlignment(playerid,t,TEXT_DRAW_ALIGN:3);
    return t;
}
stock HudSetText(p,PlayerText:draw,const text[]) {
    new payload[350];
    format(payload,sizeof payload,"!ZSU!%s",text);
    return PlayerTextDrawSetString(p,draw,payload);
}
new PlayerText:HudProbeDraw[MAX_PLAYERS],HudProbeNonce[MAX_PLAYERS];
new HudEnableAfter[MAX_PLAYERS];

stock HudProbeClear(p) {
    if(HudProbeNonce[p]) PlayerTextDrawDestroy(p,HudProbeDraw[p]);
    HudProbeNonce[p]=0;
}
stock HudProbeBegin(p) {
    if(!Healthy || !Auth[p] || !Spawned[p] || RichInterface[p]) return 0;
    HudProbeClear(p);
    HudProbeNonce[p]=random(99999999)+1;
    new text[32];format(text,sizeof text,"!ZSI!%d",HudProbeNonce[p]);
    HudProbeDraw[p]=CreatePlayerTextDraw(p,1.0,1.0,text);
    PlayerTextDrawFont(p,HudProbeDraw[p],TEXT_DRAW_FONT:1);
    PlayerTextDrawColour(p,HudProbeDraw[p],0x00000000);
    PlayerTextDrawSetShadow(p,HudProbeDraw[p],0);
    PlayerTextDrawSetOutline(p,HudProbeDraw[p],0);
    PlayerTextDrawShow(p,HudProbeDraw[p]);
    return 1;
}
stock HudProbeAccept(p,nonce,bool:streetEffects=false,bool:detail=false,bool:architecture=false) {
    if(!nonce || nonce!=HudProbeNonce[p] || !Healthy || !Auth[p] || !Spawned[p]) return 0;
    HudProbeClear(p);
    StreetEffectsReady[p]=streetEffects;StreetDetailedEffects[p]=streetEffects && detail;ArchitectureReady[p]=streetEffects && architecture;
    new now=gettime();
    // Finish reading any currently open list before switching its renderer.
    if(IsTerminalOpen(p) || GetPlayerDialogID(p)>=0) {
        HudEnableAfter[p]=now;
        return 1;
    }
    return SetInterfaceMode(p,true);
}
stock HudProbeTick(p) {
    if(HudEnableAfter[p] && !IsTerminalOpen(p) && GetPlayerDialogID(p)<0) {
        HudEnableAfter[p]=0;
        SetInterfaceMode(p,true);
    }
}
stock PlayerText:HudMenuLabel(p,Float:x,Float:y,const text[],Float:size,width,bool:twoLines=false) {
    new PlayerText:t=HudLabel(p,x,y,text,size);
    new payload[350];format(payload,sizeof payload,twoLines?"!ZSL!%d:%s":"!ZSM!%d:%s",width,text);
    PlayerTextDrawSetString(p,t,payload);
    return t;
}
stock HudBarSlot(row) {return row==3?22:3+row*4;}
stock HudDestroy(playerid) {
    if(!HUDReady[playerid]) return 0;
    for(new i;i<HUD_PARTS;i++) PlayerTextDrawDestroy(playerid,SurvivalHUD[playerid][i]);
    HUDReady[playerid]=false;
    return 1;
}
new HudPreference[MAX_PLAYERS],HudPosition[MAX_PLAYERS],HudCondition[MAX_PLAYERS];
new bool:HudRussian[MAX_PLAYERS];
stock HudLoadPreference(p) {
    new q[300];
    HudPreference[p]=0;
    HudRussian[p]=false;HudPosition[p]=0;HudCondition[p]=0;
    format(q,sizeof q,"SELECT COALESCE(u.hud_mode,0),COALESCE(u.russian,0),COALESCE(d.position,0) FROM accounts a LEFT JOIN lws_ui_preferences u ON u.account_id=a.id LEFT JOIN field_display d ON d.account=a.id WHERE a.id=%d;",Account[p]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r) {FailClosed("HUD preference");return 0;}
    if(DB_GetRowCount(r)) {
        HudPreference[p]=DB_GetFieldInt(r,0);
        HudRussian[p]=DB_GetFieldInt(r,1)!=0;
        HudPosition[p]=DB_GetFieldInt(r,2);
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
stock bool:HudSetPosition(p,position) {
    if(position<0 || position>2 || !Healthy || !Auth[p]) return false;
    new q[220];
    format(q,sizeof q,"INSERT INTO field_display VALUES(%d,%d) ON CONFLICT(account) DO UPDATE SET position=excluded.position;",Account[p],position);
    if(!SQL(q)) return false;
    HudPosition[p]=position;
    HudDestroy(p);HudCreate(p);
    return true;
}
stock Float:HudEdge(p) {return HudPosition[p]==2 ? 225.0:628.0;}
stock Float:HudTop(p,Float:y) {return HudPosition[p]==0 ? y:y-124.0;}
stock Float:HudScale(p) {
    return HudPreference[p]==1 ? 1.19 : 1.0;
}
stock PlayerText:HudStatusLabel(p,Float:x,Float:y,const text[],Float:size=0.19) {
    new Float:scale=HudScale(p);
    if(!RichInterface[p]) {
        new PlayerText:digit=CreatePlayerTextDraw(p,HudEdge(p)-x*scale,HudTop(p,y)," ");
        PlayerTextDrawFont(p,digit,TEXT_DRAW_FONT:2);
        PlayerTextDrawLetterSize(p,digit,0.21*scale,0.95*scale);
        PlayerTextDrawAlignment(p,digit,TEXT_DRAW_ALIGN:3);
        PlayerTextDrawColour(p,digit,0xFFFFFFFF);
        PlayerTextDrawSetOutline(p,digit,1);
        return digit;
    }
    new PlayerText:t=HudLabel(p,HudEdge(p)-x*scale,HudTop(p,y),text,size*scale,true);
    PlayerTextDrawLetterSize(p,t,size*scale,0.95*scale);
    return t;
}
stock HudCreate(playerid) {
    if(HUDReady[playerid]) return 1;
    new Float:scale=HudScale(playerid);
    SurvivalHUD[playerid][0]=HudSprite(playerid,HudEdge(playerid)-182.0*scale,HudTop(playerid,318.0),182.0*scale,RichInterface[playerid]?98.0:23.0,0x141B22ED);
    SurvivalHUD[playerid][1]=HudSprite(playerid,HudEdge(playerid)-182.0*scale,HudTop(playerid,318.0),2.0,RichInterface[playerid]?98.0:23.0,0xDBAA6AFF);
    SurvivalHUD[playerid][2]=HudStatusLabel(playerid,9.0,325.0,"Выживший");
    for(new row;row<4;row++) {
        new i=HudBarSlot(row);
        new Float:y=RichInterface[playerid]?341.0+float(row)*16.0:352.0+float(row)*18.0;
        if(RichInterface[playerid]) {
            new Float:left=HudEdge(playerid)-170.0*scale;
            SurvivalHUD[playerid][i]=HudLabel(playerid,left,HudTop(playerid,y)," ",0.17*scale);
            SurvivalHUD[playerid][i+1]=HudStatusLabel(playerid,10.0,y,"100%",0.17);
            SurvivalHUD[playerid][i+2]=HudSprite(playerid,left,HudTop(playerid,y+10.0),160.0*scale,3.0,0x39444BFF);
            SurvivalHUD[playerid][i+3]=CreatePlayerTextDraw(playerid,left,HudTop(playerid,y+10.0)," ");
            PlayerTextDrawColour(playerid,SurvivalHUD[playerid][i+3],0x00000000);
            PlayerTextDrawLetterSize(playerid,SurvivalHUD[playerid][i+3],0.18,0.9);
        } else {
            SurvivalHUD[playerid][i]=HudStatusLabel(playerid,104.0,y," ",0.16);
            SurvivalHUD[playerid][i+1]=HudStatusLabel(playerid,8.0,y,"100",0.18);
            SurvivalHUD[playerid][i+2]=HudSprite(playerid,HudEdge(playerid)-96.0*scale,HudTop(playerid,y+12.0),88.0*scale,3.0,0x39444BFF);
            SurvivalHUD[playerid][i+3]=HudSprite(playerid,HudEdge(playerid)-96.0*scale,HudTop(playerid,y+12.0),88.0*scale,3.0,0xE7B870FF);
        }
    }
    SurvivalHUD[playerid][15]=HudStatusLabel(playerid,8.0,408.0," ",0.18);
    SurvivalHUD[playerid][16]=HudStatusLabel(playerid,8.0,307.0," ",0.19);
    SurvivalHUD[playerid][17]=HudStatusLabel(playerid,8.0,289.0,"Действия рядом",0.19);
    SurvivalHUD[playerid][18]=HudStatusLabel(playerid,8.0,268.0," ",0.19);
    SurvivalHUD[playerid][19]=HudStatusLabel(playerid,8.0,247.0," ",0.20);
    SurvivalHUD[playerid][20]=HudStatusLabel(playerid,8.0,226.0," ",0.18);
    SurvivalHUD[playerid][21]=HudStatusLabel(playerid,8.0,209.0," ",0.18);
    HUDReady[playerid]=true;
    HudUpdate(playerid);
    return 1;
}
stock HudNotice(playerid,const text[],seconds=6) {
    if(!RichInterface[playerid] && Auth[playerid] && Spawned[playerid] && !IsPlayerNPC(playerid) &&
        (strcmp(HudNoticeText[playerid],text) || HudNoticeUntil[playerid]<=gettime()))
        RussianChat(playerid,COLOR,text);
    format(HudNoticeText[playerid],160,"%s",text);
    HudNoticeUntil[playerid]=gettime()+seconds;
    return 1;
}
stock HudUpdateCompact(p) {
    new values[3];
    values[0]=HudPercent(Hunger[p]);values[1]=HudPercent(Thirst[p]);values[2]=HudPercent(Infection[p]);
    new const colours[3]={0xE7B870FF,0x6DC8F4FF,0xB78FE3FF};
    new Float:scale=HudScale(p);
    for(new row;row<3;row++) {
        new i=3+row*4;
        new bool:visible=HudPreference[p]==2 || (row==2 ? values[row]>0 : values[row]<=35);
        if(!visible) {
            for(new part=1;part<4;part++) PlayerTextDrawHide(p,SurvivalHUD[p][i+part]);
            continue;
        }
        new value[10];
        format(value,sizeof value,"%d%%",values[row]);
        PlayerTextDrawSetString(p,SurvivalHUD[p][i+1],value);
        PlayerTextDrawColour(p,SurvivalHUD[p][i+3],colours[row]);
        PlayerTextDrawTextSize(p,SurvivalHUD[p][i+3],88.0*scale*float(values[row])/100.0,3.0);
        PlayerTextDrawShow(p,SurvivalHUD[p][i+1]);
        PlayerTextDrawShow(p,SurvivalHUD[p][i+2]);
        if(values[row]) PlayerTextDrawShow(p,SurvivalHUD[p][i+3]);
        else PlayerTextDrawHide(p,SurvivalHUD[p][i+3]);
    }
    return 1;
}
stock HudUpdate(playerid) {
    if(!HUDReady[playerid] || IsTerminalOpen(playerid)) return 0;
    FieldHudUpdate(playerid);
    if(!RichInterface[playerid]) return HudUpdateCompact(playerid);
    InteractionHint(playerid);
    new title[224],camp=PlayerCamp(playerid),colour=0xE8EEEFFF;
    if(DownUntil[playerid]>gettime()) {
        format(title,sizeof title,"Ранен · осталось %d сек",DownUntil[playerid]-gettime());
        colour=0xFF8D83FF;
    }
    else if(camp>=0 && !IsCampProtected(playerid)) {
        format(title,sizeof title,"Лагерь под атакой");
        colour=0xFF8D83FF;
    }
    else if(HP[playerid]<30.0) {
        format(title,sizeof title,"Критически мало здоровья");
        colour=0xFF8D83FF;
    }
    else if(IsCampProtected(playerid)) {
        format(title,sizeof title,"Безопасная зона");
        colour=0xB5E6ACFF;
    }
    else format(title,sizeof title,"За пределами убежища");
    HudSetText(playerid,SurvivalHUD[playerid][2],title);
    PlayerTextDrawColour(playerid,SurvivalHUD[playerid][2],colour);
    for(new i;i<3;i++) PlayerTextDrawShow(playerid,SurvivalHUD[playerid][i]);

    new values[4];
    values[0]=HudPercent(Hunger[playerid]);
    values[1]=HudPercent(Thirst[playerid]);
    values[2]=HudPercent(Infection[playerid]);
    values[3]=HudPercent(HP[playerid]);
    new const labels[][]={"Сытость","Жажда","Заражение","Здоровье"};
    for(new row;row<sizeof labels;row++) {
        new i=HudBarSlot(row),value[10],signal[44];
        format(value,sizeof value,"%d%%",values[row]);
        HudSetText(playerid,SurvivalHUD[playerid][i],labels[row]);
        HudSetText(playerid,SurvivalHUD[playerid][i+1],value);
        format(signal,sizeof signal,"!ZSB!%d:%d:%d",row,values[row],floatround(160.0*HudScale(playerid)));
        PlayerTextDrawSetString(playerid,SurvivalHUD[playerid][i+3],signal);
        for(new part;part<4;part++) PlayerTextDrawShow(playerid,SurvivalHUD[playerid][i+part]);
    }
    new flags[224];
    if(DownUntil[playerid]>gettime()) format(flags,sizeof flags,"Напарник может поднять тебя");
    else if(Bleeding[playerid] && Fracture[playerid]) format(flags,sizeof flags,"Кровотечение и перелом");
    else if(Bleeding[playerid]) format(flags,sizeof flags,"Кровотечение · нужен бинт");
    else if(Fracture[playerid]) format(flags,sizeof flags,"Перелом · нужна шина");
    if(flags[0]) {
        HudSetText(playerid,SurvivalHUD[playerid][15],flags);
        PlayerTextDrawColour(playerid,SurvivalHUD[playerid][15],0xFF8D83FF);
        PlayerTextDrawShow(playerid,SurvivalHUD[playerid][15]);
    } else PlayerTextDrawHide(playerid,SurvivalHUD[playerid][15]);
    if(HudNoticeUntil[playerid]>gettime()) {
        HudSetText(playerid,SurvivalHUD[playerid][16],HudNoticeText[playerid]);
        PlayerTextDrawShow(playerid,SurvivalHUD[playerid][16]);
    } else PlayerTextDrawHide(playerid,SurvivalHUD[playerid][16]);
    return 1;
}
stock ShowSurvivalHelp(playerid) {
    return RussianDialog(playerid,HELP_DIALOG,DIALOG_STYLE_LIST,"Справочник выжившего","Здоровье и выживание\nЛагеря и припасы\nМашины и ключи\nКоманда и спасение\nМир и экспедиции","Открыть","Закрыть");
}
stock HelpDialogResponse(playerid,dialogid,response,listitem) {
    if(dialogid==HELP_PAGE_DIALOG) return 1;
    if(dialogid!=HELP_DIALOG) return 0;
    if(!response || !Auth[playerid]) return 1;
    new body[1200];
    switch(listitem) {
        case 0:format(body,sizeof body,"В рюкзаке можно использовать воду, еду, аптечку, бинт или шину.\nВ разделе «Здоровье» доступны лечение и уход за ранами.\nДля снятия заражения нужна вакцина.");
        case 1:format(body,sizeof body,"Выбери лагерь на карте и поставь метку.\nВ убежище есть магазин, медик, склад и мастерская.\nДля работы построек может понадобиться генератор.");
        case 2:format(body,sizeof body,"Подойди к машине и нажми клавишу взаимодействия.\nДля взлома нужна отмычка. Чтобы оформить машину, изготовь ключ.\nЛичные машины сохраняются в гараже.");
        case 3:format(body,sizeof body,"В разделе «Команда» можно перевязать, поднять или перенести раненого.\nПосле ранения подожди помощи или возродись через меню «Здоровье».\nПереподключение не сбрасывает отсчёт.");
        default:format(body,sizeof body,"На тактической карте есть лагеря, вылазки, орды и машины.\nВ журнале можно отметить маршрут к текущей цели кампании.");
    }
    return RussianDialog(playerid,HELP_PAGE_DIALOG,DIALOG_STYLE_MSGBOX,"Справочник выжившего",body,"Закрыть","");
}
