new NightMenuSerial[MAX_PLAYERS];

stock NightCards(p) {
    TerminalHeader(p,"Ночной конвой · склад в доках");
    NightMenuSerial[p]=NightSerial;
    TerminalCard(p,0,"К доске отряда","Другие задания лагеря","page:45");
    switch(NightPhase) {
        case NIGHT_IDLE, NIGHT_DONE: {
            if(NightPhase==NIGHT_DONE && NightUntil>gettime()) {
                new text[95];format(text,sizeof text,"Следующий рейс доступен через %d мин.",(NightUntil-gettime()+59)/60);
                TerminalCard(p,1,"Груз доставлен",text,"page:45");
            } else TerminalCard(p,1,"Начать вылазку","Из любого основного лагеря · доставка в Энджел-Пайн","nc:start");
        }
        case NIGHT_DOCKED: {
            TerminalCard(p,1,"Отметить главный въезд","Шумный вход · внутри пригодится отмычка","nc:front");
            new Float:x,Float:y,Float:z;
            if(NightPoint(NIGHT_SIDE,x,y,z)) TerminalCard(p,2,"Отметить служебный вход","Тихий подход · сразу за внутренней дверью","nc:side");
            TerminalCard(p,3,"Найти транспорт","В багажнике должно быть 8 свободных мест","road:near");
            TerminalCard(p,4,"Техника в доках","Экспедиции за грузовиком и другой техникой","page:60");
        }
        case NIGHT_HAND: {
            TerminalCard(p,1,"Отметить Энджел-Пайн","Через южный шлюз · разгрузка внутри лагеря","nc:camp");
            if(NightCarrier==Account[p]) TerminalCard(p,2,"Положить ящик на землю","Снаружи, пешком. У машины нажми Alt для погрузки","nc:drop");
            TerminalCard(p,3,"Дороги и обходы из доков","Два автомобильных маршрута и пеший переход","region:pick:1");
        }
        case NIGHT_TRUNK: {
            TerminalCard(p,1,"Отметить машину с грузом","У остановленной машины нажми Alt → Выгрузить ящик","nc:car");
            TerminalCard(p,2,"Отметить Энджел-Пайн","Через южный шлюз · разгрузка внутри лагеря","nc:camp");
            TerminalCard(p,3,"Дороги и обходы из доков","Проверь проезды и скопления заражённых","region:pick:1");
            TerminalCard(p,4,"Гараж отряда","Отметить общий эвакуатор","page:59");
        }
        case NIGHT_GROUND: TerminalCard(p,1,"Отметить ящик","Подойди и нажми Alt → Поднять ящик","nc:ground");
    }
}
stock NightAltCards(p,id) {
    TerminalHeader(p,"Ночной конвой");
    switch(id) {
        case NIGHT_FRONT: TerminalCard(p,0,"Войти через главный подъезд","Шум привлечёт заражённых во дворе","nc:enter");
        case NIGHT_SIDE: TerminalCard(p,0,"Войти через служебную дверь","Тихий проход к грузу","nc:sneak");
        case NIGHT_PICKUP: TerminalCard(p,0,"Поднять ящик","Неси вручную или положи в багажник","nc:take");
        case NIGHT_DELIVER: TerminalCard(p,0,"Сдать груз","Свет и ворота будут восстановлены, детали отправятся на склад","nc:deliver");
    }
}
stock bool:NightMenuAction(p,const action[]) {
    if(strfind(action,"nc:")!=0) return false;
    new bool:context=TerminalPage[p]==22,target=InteractionID[p];
    if(context && (NightMenuSerial[p]!=NightSerial || !InteractionValid(p))) {
        TerminalClose(p);HudNotice(p,"Подойди к цели и снова нажми Alt.");return true;
    }
    if(!context && (TerminalPage[p]!=NIGHT_PAGE || NightMenuSerial[p]!=NightSerial)) {
        TerminalShow(p,NIGHT_PAGE);return true;
    }
    TerminalClose(p);
    new bool:done=false;
    if(context) {
        if(!strcmp(action,"nc:enter")) done=NightEnter(p,false);
        else if(!strcmp(action,"nc:sneak")) done=NightEnter(p,true);
        else if(!strcmp(action,"nc:take")) done=NightTake(p);
        else if(!strcmp(action,"nc:deliver")) done=NightDeliver(p);
        else if(!strcmp(action,"nc:load")) done=NightMoveTrunk(p,target,true);
        else if(!strcmp(action,"nc:unload")) done=NightMoveTrunk(p,target,false);
    } else if(!strcmp(action,"nc:start")) {
        if(NightStart(p)) {TerminalShow(p,NIGHT_PAGE);return true;}
    } else if(!strcmp(action,"nc:camp")) {
        if(PlayerCamp(p)!=NIGHT_CAMP) MarkCampEntrance(p,NIGHT_CAMP);
        else FieldWaypoint(p,CampPos[NIGHT_CAMP][0]+10.0,CampPos[NIGHT_CAMP][1]+5.0,CampPos[NIGHT_CAMP][2],5.0);
        return true;
    } else if(!strcmp(action,"nc:drop")) {
        done=World[p]==0 && Inside[p]==0 && !DownUntil[p] && GetPlayerState(p)==PLAYER_STATE_ONFOOT && NightGroundFromPlayer(p,true);
    } else {
        new Float:x,Float:y,Float:z;
        if(World[p]==0 && Inside[p]==0) {
            if(!strcmp(action,"nc:car") && NightPhase==NIGHT_TRUNK) {
                new v=CarByID(NightVehicle);
                if(v!=INVALID_VEHICLE_ID) done=GetVehiclePos(v,x,y,z);
            } else if(!strcmp(action,"nc:front")) done=NightPoint(NIGHT_FRONT,x,y,z);
            else if(!strcmp(action,"nc:side")) done=NightPoint(NIGHT_SIDE,x,y,z);
            else if(!strcmp(action,"nc:ground") && NightPhase==NIGHT_GROUND) done=NightPoint(NIGHT_PICKUP,x,y,z);
            if(done) {FieldWaypoint(p,x,y,z,4.0);HudNotice(p,"Точка конвоя отмечена.");return true;}
        }
    }
    if(done) HudNotice(p,"Действие сохранено. Открой «Ночной конвой», чтобы проверить груз.");
    else if(!strcmp(action,"nc:load")) HudNotice(p,"Останови доступную машину, выйди и проверь 8 свободных мест.");
    else if(!strcmp(action,"nc:start")) HudNotice(p,"Начни рейс в основном лагере.");
    else HudNotice(p,"Действие сейчас недоступно. Проверь груз и своё положение.");
    return true;
}
