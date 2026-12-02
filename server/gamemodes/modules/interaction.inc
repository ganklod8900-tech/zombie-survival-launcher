// Context menus only: Alt never spends resources by itself.
new ContextKind[MAX_PLAYERS],ContextID[MAX_PLAYERS],ContextStamp[MAX_PLAYERS];
new LastNearbyKind[MAX_PLAYERS],LastNearbyID[MAX_PLAYERS],NearbyNoticeAt[MAX_PLAYERS];

stock bool:InteractionChosen(p,kind,id,stamp) {
    if(!Auth[p] || !Spawned[p] || DownUntil[p] || World[p]!=0 || Inside[p]!=0 ||
        GetPlayerVirtualWorld(p)!=0 || GetPlayerInterior(p)!=0 ||
        (GetPlayerState(p)!=PLAYER_STATE_ONFOOT && !IsPlayerNPC(p))) return false;
    new Float:x,Float:y,Float:z;
    switch(kind) {
        case 1:return id>=0 && id<MAX_PLAYERS && Generation[id]==stamp && DownUntil[id]>gettime() && TeamNear(p,id);
        case 3:return id>0 && id<MAX_VEHICLES && VehicleID[id]==stamp && !VDead[id] && IsValidVehicle(id) &&
            GetVehicleVirtualWorld(id)==0 && GetVehiclePos(id,x,y,z) && IsPlayerInRangeOfPoint(p,4.0,x,y,z);
        case 12:return id>=0 && id<sizeof WorldLocation && RoadCacheActive[id] &&
            IsPlayerInRangeOfPoint(p,3.5,RoadCachePos[id][0],RoadCachePos[id][1],RoadCachePos[id][2]);
    }
    return false;
}
stock InteractionAlternatives(p,bool:show) {
    new row,action[80],name[MAX_PLAYER_NAME],oldKind=InteractionKind[p],oldID=InteractionID[p];
    for(new peer;peer<MAX_PLAYERS && row<8;peer++) if(peer!=p && (oldKind!=1 || oldID!=peer) && InteractionChosen(p,1,peer,Generation[peer])) {
        if(!show) return 1;
        GetPlayerName(peer,name,sizeof name);
        format(action,sizeof action,"near-select:1:%d:%d",peer,Generation[peer]);
        TerminalCard(p,row++,name,"Раненый напарник",action);
    }
    new v=NearestVehicle(p);
    if(v!=INVALID_VEHICLE_ID && (oldKind!=3 || oldID!=v) && InteractionChosen(p,3,v,VehicleID[v])) {
        if(!show) return 1;
        format(action,sizeof action,"near-select:3:%d:%d",v,VehicleID[v]);
        TerminalCard(p,row++,"Машина","Замок, зажигание и багажник",action);
    }
    for(new i;i<sizeof WorldLocation && row<11;i++) if((oldKind!=12 || oldID!=i) && InteractionChosen(p,12,i,0)) {
        if(!show) return 1;
        format(action,sizeof action,"near-select:12:%d:0",i);
        TerminalCard(p,row++,"Ящик припасов","Общий запас для всех игроков",action);
    }
    return row;
}
stock InteractionTargets(p) {
    TerminalHeader(p,"Цели рядом");
    if(!InteractionAlternatives(p,true)) TerminalCard(p,0,"Проверить место снова","Цели могли отойти или переместиться","near-default");
    return 1;
}
stock bool:InteractionTargetAction(p,const action[]) {
    if(!strcmp(action,"near-default")) {InteractionOpen(p);return true;}
    if(strfind(action,"near-select:")!=0) return false;
    new i=strfind(action,":",false,12),j=i<0?-1:strfind(action,":",false,i+1);
    if(j<0 || TerminalPage[p]!=TARGETS_PAGE) return true;
    new kind=strval(action[12]),id=strval(action[i+1]),stamp=strval(action[j+1]);
    if(!InteractionChosen(p,kind,id,stamp)) {TerminalClose(p);HudNotice(p,"Цель больше не рядом.");return true;}
    ContextKind[p]=kind;ContextID[p]=id;ContextStamp[p]=stamp;
    InteractionKind[p]=kind;InteractionID[p]=id;InteractionStamp[p]=stamp;
    TerminalShow(p,22);
    return true;
}

stock InteractionReset(playerid) {
    InteractionKind[playerid]=0;ContextKind[playerid]=0;
    InteractionID[playerid]=-1;
    InteractionStamp[playerid]=0;
}
stock bool:InteractionCandidate(playerid,Float:x,Float:y,Float:z,Float:range,&Float:best) {
    new Float:px,Float:py,Float:pz;
    GetPlayerPos(playerid,px,py,pz);
    new Float:d=(x-px)*(x-px)+(y-py)*(y-py)+(z-pz)*(z-pz);
    if(d>range*range || d>=best) return false;
    best=d;
    return true;
}
stock bool:InteractionPick(playerid,&kind,&id,&stamp) {
    kind=0;
    id=-1;
    stamp=0;
    if(Healthy && Auth[playerid] && Spawned[playerid] && !DownUntil[playerid] && RaidCurrent(playerid)>=0) {
        if(NightAlt(playerid,id)) {kind=13;stamp=NightSerial;return true;}
        if(RaidInteract(playerid,id)) {kind=9;stamp=LWRaidCycle[playerid];return true;}
        return false;
    }
    if(!Healthy || !Auth[playerid] || !Spawned[playerid] || DownUntil[playerid] || GetPlayerVirtualWorld(playerid)!=0 || GetPlayerInterior(playerid)!=0) return false;
    new gate=CampGateNear(playerid);
    if(GetPlayerState(playerid)==PLAYER_STATE_DRIVER && gate>=0) {kind=10;id=gate;return true;}
    if(GetPlayerState(playerid)==PLAYER_STATE_DRIVER || GetPlayerState(playerid)==PLAYER_STATE_PASSENGER) {
        new v=GetPlayerVehicleID(playerid);
        if(v>0 && v<MAX_VEHICLES && VehicleID[v] && !VDead[v]) {
            kind=3;
            id=v;
            stamp=VehicleID[v];
            return true;
        }
        return false;
    }
    if(GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT && !IsPlayerNPC(playerid)) return false;
    new Float:best=26.0,Float:x,Float:y,Float:z;
    // A fallen teammate takes priority over nearby scenery.
    for(new p;p<MAX_PLAYERS;p++) if(p!=playerid && Auth[p] && Spawned[p] && DownUntil[p]>gettime() && TeamNear(playerid,p,3.0)) {
        GetPlayerPos(p,x,y,z);
        if(InteractionCandidate(playerid,x,y,z,3.0,best)) {
            kind=1;
            id=p;
            stamp=Generation[p];
        }
    }
    if(kind==1) return true;
    if(gate>=0) {kind=10;id=gate;return true;}
    if(NightAlt(playerid,id)) {kind=13;stamp=NightSerial;return true;}
    for(new i;i<INFECTED_BODIES;i++) if(BodyExpire[i]>gettime() &&
        InteractionCandidate(playerid,BodyPos[i][0],BodyPos[i][1],BodyPos[i][2],3.1,best)) {
        kind=11;id=i;stamp=BodySerial[i];
    }
    for(new c;c<CAMP_COUNT;c++) for(new a;a<4;a++) if(IsValidActor(CampActors[c][a])) {
        GetActorPos(CampActors[c][a],x,y,z);
        if(InteractionCandidate(playerid,x,y,z,3.0,best)) {
            kind=2;
            id=c*4+a;
            stamp=0;
        }
    }
    new v=NearestVehicle(playerid);
    if(v!=INVALID_VEHICLE_ID && GetVehicleVirtualWorld(v)==0) {
        GetVehiclePos(v,x,y,z);
        if(InteractionCandidate(playerid,x,y,z,4.0,best)) {
            kind=3;
            id=v;
            stamp=VehicleID[v];
        }
    }
    for(new s;s<10;s++) if(InteractionCandidate(playerid,Sites[s][0],Sites[s][1],Sites[s][2],5.0,best)) {
        kind=4;
        id=s;
        stamp=0;
    }
    for(new c;c<CAMP_COUNT;c++) {
        if(IsValidObject(GeneratorObject[c])) {
            GetObjectPos(GeneratorObject[c],x,y,z);
            if(InteractionCandidate(playerid,x,y,z,3.0,best)) {
                kind=6;
                id=c;
                stamp=GeneratorObject[c];
            }
        }
        if(InteractionCandidate(playerid,CampPos[c][0]-8.0,CampPos[c][1]-8.0,CampPos[c][2],3.0,best)) {
            kind=7;
            id=c;
            stamp=0;
        }
        for(new k;k<3;k++) if(IsValidObject(FacilityObject[c][k])) {
            GetObjectPos(FacilityObject[c][k],x,y,z);
            if(InteractionCandidate(playerid,x,y,z,3.0,best)) {
                kind=8;
                id=c*3+k;
                stamp=FacilityObject[c][k];
            }
        }
    }
    for(new i;i<sizeof WorldLocation;i++) if(RoadCacheActive[i] &&
        InteractionCandidate(playerid,RoadCachePos[i][0],RoadCachePos[i][1],RoadCachePos[i][2],3.5,best)) {
        kind=12;id=i;stamp=0;
    }
    BlackoutNear(playerid,kind,id,stamp,best);
    new q[500];
    GetPlayerPos(playerid,x,y,z);
    format(q,sizeof q,"SELECT id,x,y,z FROM world_traces WHERE kind=0 AND claimed_by IS NULL AND expires>%d AND (x-(%.4f))*(x-(%.4f))+(y-(%.4f))*(y-(%.4f))+(z-(%.4f))*(z-(%.4f))<9 ORDER BY id DESC LIMIT 16;",gettime(),x,x,y,y,z,z);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(r) {
        for(new i,n=DB_GetRowCount(r);i<n;i++) {
            if(InteractionCandidate(playerid,DB_GetFieldFloat(r,1),DB_GetFieldFloat(r,2),DB_GetFieldFloat(r,3),3.0,best)) {
                kind=5;
                id=DB_GetFieldInt(r,0);
                stamp=id;
            }
            DB_SelectNextRow(r);
        }
        DB_FreeResultSet(r);
    }
    if(!kind && StreetCell(playerid)>=0) {kind=16;id=0;}
    return kind!=0;
}
stock bool:InteractionValid(playerid) {
    if(ContextKind[playerid]) return InteractionKind[playerid]==ContextKind[playerid] && InteractionID[playerid]==ContextID[playerid] && InteractionStamp[playerid]==ContextStamp[playerid] && InteractionChosen(playerid,ContextKind[playerid],ContextID[playerid],ContextStamp[playerid]);
    new kind,id,stamp;
    return InteractionKind[playerid]!=0 && InteractionPick(playerid,kind,id,stamp) && kind==InteractionKind[playerid] && id==InteractionID[playerid] && stamp==InteractionStamp[playerid];
}
stock InteractionHint(playerid) {
    if(!HUDReady[playerid]) return 0;
    new kind,id,stamp,text[320];
    if(!InteractionPick(playerid,kind,id,stamp)) {
        LastNearbyKind[playerid]=0;
        PlayerTextDrawHide(playerid,SurvivalHUD[playerid][17]);
        return 0;
    }
    switch(kind) {
        case 1:format(text,sizeof text,"Рядом раненый напарник");
        case 2:format(text,sizeof text,"Рядом: %s",id%4==0 ? "Торговец лагеря":id%4==1 ? "Медик лагеря":id%4==2 ? "Механик лагеря":"Охрана лагеря");
        case 3: {
            if(VLocked[id] && !HasCarKey(playerid,id)) format(text,sizeof text,"Взлом за 1 отмычку · есть %d",LockpickCount(playerid));
            else format(text,sizeof text,"Рядом машина: мотор, замок, багажник");
        }
        case 4:format(text,sizeof text,"Рядом припасы для обыска");
        case 5:format(text,sizeof text,"Рядом брошенный рюкзак");
        case 6:format(text,sizeof text,"Рядом генератор");
        case 7:format(text,sizeof text,"Рядом общий склад");
        case 10:format(text,sizeof text,"Рядом ворота лагеря");
        case 11:format(text,sizeof text,"Рядом добыча заражённого");
        case 12:format(text,sizeof text,"Рядом ящик припасов");
        case 14:format(text,sizeof text,"Рядом распредщит");
        case 15:format(text,sizeof text,"Рядом объект карты");
        case 16:format(text,sizeof text,"Обыскать улицу");
        case 13:format(text,sizeof text,"Рядом цель ночного конвоя");
        case 9: {
            if(id==0) format(text,sizeof text,"Вскрыть дверь за 1 отмычку · есть %d",LockpickCount(playerid));
            else if(id==5) format(text,sizeof text,"Рядом выход из здания");
            else if(id==6) format(text,sizeof text,"Рядом служебный выход");
            else format(text,sizeof text,"Рядом контейнер для обыска");
        }
        case 8:format(text,sizeof text,"Рядом: %s",id%3==0 ? "Водосборник":id%3==1 ? "Огород лагеря":"Верстак");
    }
    if(!RichInterface[playerid]) {
        if(!IsPlayerNPC(playerid) && (LastNearbyKind[playerid]!=kind || LastNearbyID[playerid]!=id) && NearbyNoticeAt[playerid]<=gettime()) {
            new line[350];format(line,sizeof line,"Alt · %s",text);
            RussianChat(playerid,COLOR,line);
            LastNearbyKind[playerid]=kind;LastNearbyID[playerid]=id;NearbyNoticeAt[playerid]=gettime()+12;
        }
        return 1;
    }
    new label[350];format(label,sizeof label,"Alt · %s",text);
    HudSetText(playerid,SurvivalHUD[playerid][17],label);
    PlayerTextDrawShow(playerid,SurvivalHUD[playerid][17]);
    return 1;
}
stock InteractionOpen(playerid) {
    if(WVehicle[playerid]) {
        ShowWorkshop(playerid);
        return 1;
    }
    ContextKind[playerid]=0;
    new kind,id,stamp;
    if(!InteractionPick(playerid,kind,id,stamp)) {
        HudNotice(playerid,"Рядом нет доступных действий");
        return 0;
    }
    InteractionKind[playerid]=kind;
    InteractionID[playerid]=id;
    InteractionStamp[playerid]=stamp;
    return TerminalShow(playerid,22);
}
stock InteractionCards(playerid) {
    if(!InteractionValid(playerid)) {
        TerminalHeader(playerid,"Подойди ближе к цели");
        return 0;
    }
    new action[80],kind=InteractionKind[playerid],id=InteractionID[playerid];
    if(kind==3 || kind==10 || kind==13) NightMenuSerial[playerid]=NightSerial;
    switch(kind) {
        case 1: {
            new name[MAX_PLAYER_NAME],title[128];GetPlayerName(id,name,sizeof name);format(title,sizeof title,"Помощь игроку %s [%d]",name,id);TerminalHeader(playerid,title);
            format(action,sizeof action,"/aid revive %d",id);
            TerminalCard(playerid,0,"Поднять напарника","Нужна аптечка",action);
            format(action,sizeof action,"/aid bandage %d",id);
            TerminalCard(playerid,1,"Бинт","Нужен бинт",action);
            format(action,sizeof action,"/aid carry %d",id);
            TerminalCard(playerid,2,"Нести","Перенести напарника",action);
            format(action,sizeof action,"/aid load %d",id);
            TerminalCard(playerid,3,"Посадить в машину","Нужна подходящая машина рядом",action);
        }
        case 2: {
            TerminalHeader(playerid,"Персонал лагеря · выбери услугу");
            switch(id%4) {
                case 0:{
                    TerminalCard(playerid,0,"Купить припасы","Еда, вода, лекарства, инструменты","page:15");
                    TerminalCard(playerid,1,"Оружие и патроны","Покупки сохраняются в твоём мире","page:77");
                }
                case 1:TerminalCard(playerid,0,"Медик · $50","Лечение ран и травм","medic");
                case 2:{
                    TerminalCard(playerid,0,"Тюнинг","Привези машину в мастерскую","/tune");
                    TerminalCard(playerid,1,"Ключи и ремонт","Нужны ключи или инструменты","page:3");
                }
                case 3:TerminalCard(playerid,0,"Маршруты к лагерям","Найти другое убежище","page:16");
            }
            TerminalCard(playerid,3,"Услуги лагеря","Склад и строительство","page:14");
        }
        case 3: {
            new title[160],condition[160];
            format(title,sizeof title,"%s · топливо %.0f%% · аккумулятор %.0f%%",VLocked[id]?"Заперта":"Дверь открыта",VFuel[id],VBattery[id]);
            format(condition,sizeof condition,"Двигатель %.0f%% · %s",VEngine[id],CanDriveCar(playerid,id)?"доступ к зажиганию есть":"нужен ключ или временный доступ");
            TerminalHeader(playerid,title);
            TerminalCard(playerid,0,"Двигатель",condition,"/engine");
            TerminalCard(playerid,1,"Запереть или открыть","Нужен ключ","/lock");
            format(action,sizeof action,"Нужна 1 отмычка · есть %d",LockpickCount(playerid));
            TerminalCard(playerid,2,VLocked[id] ? "Взломать":"Подключить зажигание",VLocked[id] ? action:"7 секунд · отмычка не нужна","/breakin");
            TerminalCard(playerid,3,"Сделать ключ","Временный доступ, инструменты, 2 детали и 2 лома","/keycraft");
            TerminalCard(playerid,4,"Багажник","Выбери предмет для передачи","page:1");
            TerminalCard(playerid,5,"Заправить","Потратить топливо из рюкзака","/refuel");
            TerminalCard(playerid,6,"Починить","Нужны инструменты и детали","/repair");
            TerminalCard(playerid,7,"Диагностика и оснащение","Поломки, запчасти, тюнинг и права","vf:nearby");
            if(FieldIsDonor(id)) TerminalCard(playerid,10,"Извлечь узел для тюнинга","Нужны инструменты · один на донора","mw:salvage");
            if(NightTrunkSpace(id)) TerminalCard(playerid,8,"Выгрузить ящик конвоя","Остановись и подойди к багажнику пешком","nc:unload");
            else if(NightPhase==NIGHT_HAND && NightCarrier==Account[playerid]) TerminalCard(playerid,8,"Погрузить ящик конвоя","Нужно 8 свободных мест","nc:load");
        }
        case 4: {
            TerminalHeader(playerid,"Точка припасов");
            TerminalCard(playerid,0,"Обыскать","Займёт время. Следи за заражёнными","/search");
            TerminalCard(playerid,1,"Другие экспедиции","Выбрать маршрут","page:5");
            for(new site;site<4;site++) if(IsPlayerInRangeOfPoint(playerid,5.0,LWRaidEntry[site][0],LWRaidEntry[site][1],LWRaidEntry[site][2])) {
                format(action,sizeof action,"lwraid:%d",site);
                TerminalCard(playerid,2,"Вход в вылазку",LWRaidNames[site],action);
                break;
            }
        }
        case 5: {
            TerminalHeader(playerid,"Брошенный рюкзак");
            format(action,sizeof action,"/trace take %d",id);
            TerminalCard(playerid,0,"Забрать содержимое","В рюкзаке нужно свободное место",action);
        }
        case 6: {
            TerminalHeader(playerid,"Генератор лагеря");
            TerminalCard(playerid,0,"Переключатель питания","Включить или выключить","/generator toggle");
            TerminalCard(playerid,1,"Долить топливо","Потратить топливо из рюкзака","/generator fuel");
        }
        case 7: {
            TerminalHeader(playerid,"Общий склад лагеря");
            TerminalCard(playerid,0,"Открыть склад","Выбери предмет и количество","page:1");
        }
        case 9:LivingMenuCards(playerid,40);
        case 16:TerminalHeader(playerid,"Поиск припасов на улице");
        case 14,15:BlackoutTargetCards(playerid,kind,id);
        case 13:NightAltCards(playerid,id);
        case 10: {
            new camp=id%CAMP_COUNT,detail[160];
            TerminalHeader(playerid,CampNames[camp]);
            if(id>=CAMP_COUNT) TerminalCard(playerid,0,"Аварийный выход","Только наружу при осаде или поломке","gate-open");
            else {
                format(detail,sizeof detail,"Охрана зачистит подход и откроет ворота · прочность %d%%",CampIntegrity[camp]);
                TerminalCard(playerid,0,"Вызвать охрану",detail,"gate-open");
            }
            TerminalCard(playerid,1,"Доска отряда","Можно пополнить склад или починить ворота","page:45");
            if(id==NIGHT_CAMP && !CampIntegrity[camp] && NightPhase==NIGHT_HAND && NightCarrier==Account[playerid])
                TerminalCard(playerid,2,"Передать ящик охране","При заклинивших воротах груз примут у шлюза","nc:deliver");
        }
        case 12: {
            TerminalHeader(playerid,"Оставленные припасы");
            new detail[160],left=RoadCacheDelay(id);
            if(left) format(detail,sizeof detail,"Кто-то уже обыскал ящик. Осталось %d сек.",left);
            else format(detail,sizeof detail,"Свободное место в рюкзаке · добыча общая");
            TerminalCard(playerid,0,"Обыскать ящик",detail,"road-cache");
            TerminalCard(playerid,1,"Доска отряда","Проверить, есть ли здесь цель отряда","page:45");
            for(new s;s<sizeof CarRescueSlots;s++) if(CarRescueSlots[s]==id && FieldRescueStatus(s)==1) {
                format(action,sizeof action,"vf:takekey:%d",s);
                TerminalCard(playerid,2,"Искать ключ от редкой машины","Подойдёт для запуска после ремонта",action);
            }
        }
        case 11: {
            TerminalHeader(playerid,"Добыча заражённого");
            new detail[110];format(detail,sizeof detail,"Забрать: %s",ItemLabels[BodyItem[id]]);
            TerminalCard(playerid,0,"Обыскать","Свободное место в рюкзаке","infected-body");
            TerminalCard(playerid,1,detail,"Добыча общая, забирается один раз","infected-body");
        }
        case 8: {
            TerminalHeader(playerid,"Постройки лагеря");
            if(id%3==0) TerminalCard(playerid,0,"Собрать воду","Когда водосборник наполнится","/facility harvest water");
            else if(id%3==1) {
                TerminalCard(playerid,0,"Ухаживать за грядками","Потратить припасы на выращивание","/facility tend");
                TerminalCard(playerid,1,"Собрать урожай","Когда урожай созреет","/facility harvest garden");
            }
            else {
                TerminalCard(playerid,0,"Изготовление","Посмотреть рецепты и стоимость","page:2");
                TerminalCard(playerid,1,"Улучшения машины","Аккумуляторы и комплектующие","page:21");
            }
        }
    }
    new cell=StreetCell(playerid);
    if(cell>=0 && TerminalRows[playerid]<11) {
        new detail[160],left=StreetRest(playerid,cell);
        if(left) format(detail,sizeof detail,"Новый поиск через %d сек.",left);
        else format(detail,sizeof detail,"Обшарь окрестности за 4 секунды · нужно место в рюкзаке");
        TerminalCard(playerid,TerminalRows[playerid],"Обыскать улицу",detail,"street:search");
    }
    if(TerminalRows[playerid]<10 && InteractionAlternatives(playerid,false))
        TerminalCard(playerid,TerminalRows[playerid],"Другая цель рядом","Выбрать машину, напарника или ящик","page:53");
    return 1;
}
