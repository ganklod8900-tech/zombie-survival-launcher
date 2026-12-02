#define CAR_ACCOUNT_PAGE 63
#define CAR_CARGO_PAGE 64
new FieldMenuStable[MAX_PLAYERS],FieldMenuBuild[MAX_PLAYERS],FieldMenuRights[MAX_PLAYERS];
new const FieldRightsNames[][]={"Отозвать доступ","Только руль","Только багажник","Руль и багажник"};
new const FieldBuildDetails[][]={
    "Снять полевой комплект, если груз помещается",
    "Тише на 21 м · меньше расход топлива",
    "+12 мест в багажнике · выше расход топлива",
    "+4 места · зарядка и помощь соседней машине",
    "Меньше износ шин за городом",
    "Лучшая помощь раненым в салоне · минус 4 места"
};
stock VehicleFieldTarget(p,bool:nearby=true) {
    new id=GetPlayerVehicleID(p);
    if(!id && nearby) id=NearestVehicle(p);
    if(id<=0 || id>=MAX_VEHICLES || !VehicleID[id] || VDead[id] || !IsValidVehicle(id)) return INVALID_VEHICLE_ID;
    return id;
}
stock FieldCarOpen(p,v) {
    if(v<=0 || v>=MAX_VEHICLES || !VehicleID[v] || VDead[v]) return 0;
    FieldMenuStable[p]=VehicleID[v];
    return TerminalShow(p,CAR_FIELD_PAGE);
}
stock FieldCarCards(p,page) {
    new v=CarByID(FieldMenuStable[p]),detail[190],action[80],name[100],row;
    if(page==GARAGE_FIELD_PAGE) {
        TerminalHeader(p,"Машины пустоши");
        TerminalCard(p,0,"Личные машины","Состояние, парковка, тюнинг и багажник","page:4");
        TerminalCard(p,1,"Гараж отряда","Общий эвакуатор лагеря и доступ экипажа","page:59");
        TerminalCard(p,2,"Экспедиции за техникой","Грузовик, внедорожник и скорая","page:60");
        TerminalCard(p,3,"Осмотреть ближайшую машину","Диагностика, полевой ремонт, запчасти","vf:nearest");
        TerminalCard(p,4,"Штурман и эвакуация","Передать точку экипажу или работать с тросом","page:62");
        TerminalCard(p,5,"Склад узлов мастерской","Детали, испытания и установка","page:67");
        return 1;
    }
    if(page==CAR_CARGO_PAGE) {
        TerminalHeader(p,"Содержимое багажника");
        new stable=TerminalItem[p],q[395];
        format(q,sizeof q,"SELECT c.item,c.qty FROM vehicle_cargo c JOIN vehicles v ON v.id=c.vehicle_id WHERE v.id=%d AND v.owner_id=%d AND c.qty>0 ORDER BY c.item LIMIT 11;",stable,Account[p]);
        new DBResult:r=DB_ExecuteQuery(Database,q);
        if(r) {
            for(new i,n=DB_GetRowCount(r);i<n;i++) {
                new item=DB_GetFieldInt(r,0);
                if(item>=0 && item<ITEMS) {
                    format(detail,sizeof detail,"Количество: %d",DB_GetFieldInt(r,1));
                    TerminalCard(p,row++,ItemLabels[item],detail,"page:11");
                }
                DB_SelectNextRow(r);
            }
            DB_FreeResultSet(r);
        }
        if(v==INVALID_VEHICLE_ID || VehicleID[v]!=stable) v=CarByID(stable);
        if(v!=INVALID_VEHICLE_ID && VOwner[v]==Account[p] && NightTrunkSpace(v))
            TerminalCard(p,row++,"Груз конвоя","Занимает 8 мест","page:11");
        if(!row) TerminalCard(p,0,"Багажник пуст","Можно загрузить припасы рядом с машиной","page:11");
        return 1;
    }
    if(page==CAR_FLEET_PAGE) {
        TerminalHeader(p,"Гаражи отряда");
        for(new c;c<CAMP_COUNT;c++) {
            new live=CarByID(CarFleetID[c]);
            format(detail,sizeof detail,"%s · %s",CampNames[c],CarFleetID[c]?(live==INVALID_VEHICLE_ID?"разбит":"эвакуатор на карте"):"эвакуатор ещё не собран");
            format(action,sizeof action,"vf:camp:%d",c);
            TerminalCard(p,row++,CampNames[c],detail,action);
            if(PlayerCamp(p)==c) {
                if(!CarFleetID[c]) {
                    format(action,sizeof action,"vf:fund:%d",c);
                    TerminalCard(p,row++,"Собрать эвакуатор","Со склада: 8 деталей, 8 лома, 2 топлива",action);
                } else if(CarFleetCaptain[c]==Account[p] && live==INVALID_VEHICLE_ID) {
                    format(action,sizeof action,"vf:restore:%d",c);
                    TerminalCard(p,row++,"Восстановить эвакуатор","Со склада: 4 детали, 4 лома, 1 топливо",action);
                } else if(CarFleetCaptain[c]==Account[p]) {
                    format(action,sizeof action,"vf:policy:%d",c);
                    TerminalCard(p,row++,CarFleetPublic[c]?"Ограничить доступ":"Открыть доступ отряду",CarFleetPublic[c]?"Только по разрешениям и для ответственного":"Все участники мира смогут водить и открывать багажник",action);
                }
            }
        }
        return 1;
    }
    if(page==CAR_EXPEDITION_PAGE) {
        TerminalHeader(p,"Экспедиции за техникой");
        for(new s;s<sizeof CarRescueNames;s++) {
            new status=FieldRescueStatus(s);
            if(status==1) {
                format(action,sizeof action,"vf:keyroute:%d",s);
                TerminalCard(p,row++,CarRescueNames[s],"Отметить тайник с оригинальным ключом",action);
                format(action,sizeof action,"vf:rarecar:%d",s);
                TerminalCard(p,row++,"Отметить машину","Пригодятся инструменты, детали и заряд",action);
                format(action,sizeof action,"vf:takekey:%d",s);
                if(!CarRescueKey[s]) TerminalCard(p,row++,"Найти ключ у тайника","Ищи документы в отмечённом ящике",action);
            } else if(CarRescueCooldown[s]<=gettime()) {
                format(action,sizeof action,"vf:expedition:%d",s);
                TerminalCard(p,row++,CarRescueNames[s],"Взять вылазку из основного лагеря",action);
            } else {
                format(detail,sizeof detail,"Следующий поиск через %d мин",(CarRescueCooldown[s]-gettime()+59)/60);
                TerminalCard(p,row++,CarRescueNames[s],detail,"page:59");
            }
        }
        return 1;
    }
    if(page==CAR_CREW_PAGE) {
        TerminalHeader(p,"Экипаж и эвакуация");
        TerminalCard(p,0,"Передать точку экипажу","Штурману на пассажирском месте нужна активная метка","vf:share");
        v=VehicleFieldTarget(p);
        if(v!=INVALID_VEHICLE_ID && (VModel[v]==525 || ModWinch(v))) {
            FieldMenuStable[p]=VehicleID[v];
            if(VTowTarget[v]) TerminalCard(p,1,"Отцепить машину","Останови эвакуатор перед отцеплением","vf:untow");
            else {
                TerminalCard(p,1,"Зацепить соседнюю машину","Подведи эвакуатор к кузову и остановись","vf:tow");
                TerminalCard(p,2,"Подтянуть лебёдкой","Подтянуть неподвижную машину на ровное место","vf:winch");
            }
        }
        if(v!=INVALID_VEHICLE_ID && ModEquipped(v,PART_LIGHT)) TerminalCard(p,4,"Переключить экспедиционные фары","Нужен доступ к машине","mw:lights");
        if(v!=INVALID_VEHICLE_ID && (VFieldBuild[v]==5 || ModMedic(v)))
            TerminalCard(p,3,"Помощь в салоне","Лечение напарника в стоящей машине","page:6");
        return 1;
    }
    if(v==INVALID_VEHICLE_ID || VDead[v]) {
        TerminalHeader(p,"Машина недоступна");
        TerminalCard(p,0,"Гараж","Выбрать другую машину","page:55");
        return 1;
    }
    switch(page) {
        case CAR_FIELD_PAGE: {
            new VEHICLE_PANEL_STATUS:panels,VEHICLE_DOOR_STATUS:doors,VEHICLE_LIGHT_STATUS:lights,VEHICLE_TYRE_STATUS:tyres;
            GetVehicleDamageStatus(v,panels,doors,lights,tyres);
            format(name,sizeof name,"Машина №%d · %s",VehicleID[v],FieldIsDonor(v)?"донор":
                (VFuel[v]<1.0 || VEngine[v]<1.0 || VBattery[v]<1.0 || VTyres[v]<25.0 || tyres)?"нужен ремонт":"на ходу");
            TerminalHeader(p,name);
            format(detail,sizeof detail,"Топливо %.0f%% · заряд %.0f%% · мотор %.0f%% · запас %d км",VFuel[v],VBattery[v],VEngine[v],FieldRangeKm(v,VFieldBuild[v]));
            TerminalCard(p,row++,"Показания",detail,"page:56");
            format(detail,sizeof detail,"Шины %.0f%% · повреждения колёс: %s · запасок у тебя: %d",VTyres[v],tyres?"есть":"нет",FieldSpareCount(p));
            TerminalCard(p,row++,"Поставить запаску",detail,"vf:spare");
            TerminalCard(p,row++,"Установить аккумулятор","Поменять на лучший из рюкзака","vf:battery");
            TerminalCard(p,row++,"Подлатать двигатель","Инструменты, 2 детали и 1 лом → 60%","vf:engine");
            if(FieldIsDonor(v)) {
                TerminalCard(p,row++,"Снять аккумулятор","Сохраняет фактический заряд","vf:strip:0");
                TerminalCard(p,row++,"Снять колесо","Оставляет донора без годной резины","vf:strip:1");
                TerminalCard(p,row++,"Снять деталь двигателя","Разборка возможна один раз","vf:strip:2");
            }
            if(FieldCanManage(p,v)) {
                TerminalCard(p,row++,"Комплект и тюнинг",CarBuildName[VFieldBuild[v]],"page:57");
                TerminalCard(p,row++,"Права на машину","Выдать руль, багажник или оба права","page:61");
            }
            if((VFieldBuild[v]==3 || ModCharger(v)) && CanDriveCar(p,v)) {
                TerminalCard(p,row++,"Зарядить запасной аккумулятор","Сервисная машина · 1 топливо","vf:charge");
                TerminalCard(p,row++,"Помочь соседней машине","Подлатать мотор в радиусе 12 м","vf:assist");
            }
            if(VModel[v]==525 || ModWinch(v)) TerminalCard(p,row++,"Эвакуатор","Трос, лебёдка и отцепление","page:62");
            if(VTowSource[v] && FieldCanService(p,v)) TerminalCard(p,row++,"Снять трос с этой машины","Эвакуатор должен остановиться","vf:targetoff");
            TerminalCard(p,row++,"Состояние узлов","Износ и причина последнего повреждения","page:71");
            TerminalCard(p,row,"Изготовить запаску","Мастерская · 1 лом, 2 ткани и инструменты","vf:craft");
        }
        case CAR_BUILD_PAGE: {
            TerminalHeader(p,"Полевые комплекты");
            for(new i;i<CAR_BUILD_COUNT;i++) {
                format(action,sizeof action,"vf:build:%d",i);
                TerminalCard(p,row++,CarBuildName[i],i==VFieldBuild[v]?"Установлен":FieldBuildDetails[i],action);
            }
            TerminalCard(p,row,"Открыть мастерскую","Узлы, склад, обвес и предпросмотр","/tune");
        }
        case CAR_BUILD_CONFIRM: {
            new current=VFieldBuild[v],build=FieldMenuBuild[p];
            TerminalHeader(p,CarBuildName[build]);
            format(detail,sizeof detail,"Багажник %d → %d · запас хода %d → %d км · шум %d → %d м",
                VehicleCapacity(v),VehicleCapacity(v)-CarBuildCargo[current]+CarBuildCargo[build],
                FieldRangeKm(v,current),FieldRangeKm(v,build),FieldNoiseRadius(v),VMods[v][2]?29:CarBuildNoise[build]);
            TerminalCard(p,0,"Сравнение",detail,"page:57");
            format(detail,sizeof detail,"Детали %d · лом %d · нужна мастерская с питанием",CarBuildParts[build],CarBuildScrap[build]);
            TerminalCard(p,1,"Установить",detail,"vf:confirm");
        }
        case CAR_ROLES_PAGE: {
            TerminalHeader(p,"Доступ к машине");
            for(new i;i<=FIELD_BOTH;i++) {
                format(action,sizeof action,"vf:right:%d",i);
                TerminalCard(p,row++,FieldRightsNames[i],"Выбрать аккаунт отряда",action);
            }
        }
        case CAR_ACCOUNT_PAGE: {
            TerminalHeader(p,FieldRightsNames[FieldMenuRights[p]]);
            new q[375];
            format(q,sizeof q,"SELECT a.id,a.name,COALESCE(k.rights,0) FROM accounts a LEFT JOIN vehicle_role_keys k ON k.account_id=a.id AND k.vehicle_id=%d AND k.epoch=%d WHERE a.id<>%d ORDER BY a.name LIMIT 10;",VehicleID[v],VKeyEpoch[v],Account[p]);
            new DBResult:r=DB_ExecuteQuery(Database,q);
            if(r) {
                for(new i,n=DB_GetRowCount(r);i<n;i++) {
                    new account=DB_GetFieldInt(r,0);
                    DB_GetFieldString(r,1,name,sizeof name);
                    format(action,sizeof action,"vf:account:%d",account);
                    TerminalCard(p,row++,name,FieldRightsNames[DB_GetFieldInt(r,2)],action);
                    DB_SelectNextRow(r);
                }
                DB_FreeResultSet(r);
            }
        }
    }
    return 1;
}
stock bool:FieldCarAction(p,const action[]) {
    if(strfind(action,"vf:")!=0) return false;
    if(!strcmp(action,"vf:nearby") && InteractionKind[p]==3 && InteractionValid(p)) {FieldCarOpen(p,InteractionID[p]);return true;}
    if(!strcmp(action,"vf:nearest")) {
        new v=VehicleFieldTarget(p);
        if(v==INVALID_VEHICLE_ID) {TerminalClose(p);HudNotice(p,"Подойди к машине.");}
        else FieldCarOpen(p,v);
        return true;
    }
    if(!strfind(action,"vf:build:")) {
        new build=strval(action[9]);if(build>=0 && build<CAR_BUILD_COUNT) {FieldMenuBuild[p]=build;TerminalShow(p,CAR_BUILD_CONFIRM);}
        return true;
    }
    if(!strfind(action,"vf:right:")) {
        new rights=strval(action[9]);if(rights>=0 && rights<=FIELD_BOTH) {FieldMenuRights[p]=rights;TerminalShow(p,CAR_ACCOUNT_PAGE);}
        return true;
    }
    new v=CarByID(FieldMenuStable[p]),bool:ok=false;
    TerminalClose(p);
    if(!strfind(action,"vf:camp:")) {
        new c=strval(action[8]);
        if(c>=0 && c<CAMP_COUNT && GetPlayerVirtualWorld(p)==0) {
            new live=CarByID(CarFleetID[c]),Float:x,Float:y,Float:z;
            if(live!=INVALID_VEHICLE_ID && GetVehiclePos(live,x,y,z)) ok=FieldWaypoint(p,x,y,z,6.0,"Эвакуатор отряда");
            else ok=MarkCampEntrance(p,c)!=0;
        }
    } else if(!strfind(action,"vf:fund:")) ok=FieldFleetCreate(p,strval(action[8]));
    else if(!strfind(action,"vf:restore:")) ok=FieldFleetRestore(p,strval(action[11]));
    else if(!strfind(action,"vf:policy:")) ok=FieldFleetToggle(p,strval(action[10]));
    else if(!strfind(action,"vf:expedition:")) {
        new s=strval(action[14]),Float:x,Float:y,Float:z;
        ok=FieldRescueStart(p,s);
        if(ok && FieldRescueKeyPoint(s,x,y,z)) FieldWaypoint(p,x,y,z,5.0,"Тайник с ключом");
    } else if(!strfind(action,"vf:takekey:")) ok=FieldRescueOpen(p,strval(action[11]));
    else if(!strfind(action,"vf:keyroute:") || !strfind(action,"vf:rarecar:")) {
        new bool:rare=!strfind(action,"vf:rarecar:"),s=strval(action[rare?11:12]),Float:x,Float:y,Float:z;
        if(s>=0 && s<sizeof CarRescueNames && FieldRescueStatus(s)==1 && GetPlayerVirtualWorld(p)==0) {
            new live=CarByID(CarRescueID[s]);
            if(rare ? GetVehiclePos(live,x,y,z) : FieldRescueKeyPoint(s,x,y,z))
                ok=FieldWaypoint(p,x,y,z,5.0,rare?CarRescueNames[s]:"Тайник с ключом");
        }
    } else if(!strcmp(action,"vf:share")) ok=FieldCrewMark(p)>0;
    else if(!strcmp(action,"vf:craft")) ok=FieldCraftSpare(p);
    else if(v!=INVALID_VEHICLE_ID && !VDead[v]) {
        if(!strcmp(action,"vf:spare")) ok=FieldRepair(p,v,1);
        else if(!strcmp(action,"vf:battery")) ok=BatteryCar(p,v,false);
        else if(!strcmp(action,"vf:engine")) ok=FieldRepair(p,v,2);
        else if(!strfind(action,"vf:strip:")) ok=FieldSalvage(p,v,strval(action[9]));
        else if(!strcmp(action,"vf:confirm")) ok=FieldSetBuild(p,v,FieldMenuBuild[p]);
        else if(!strfind(action,"vf:account:")) ok=FieldRoleAssign(p,v,strval(action[11]),FieldMenuRights[p]);
        else if(!strcmp(action,"vf:tow") || !strcmp(action,"vf:winch"))
            ok=FieldTowConnect(p,v,FieldTowTarget(p,v),!strcmp(action,"vf:winch"));
        else if(!strcmp(action,"vf:untow")) {
            if(CarStopped(v) && CanDriveCar(p,v) && (GetPlayerVehicleID(p)==v || CarJobNear(p,v))) ok=FieldTowRelease(v)!=0;
        } else if(!strcmp(action,"vf:targetoff")) {
            if(VTowSource[v] && CarJobNear(p,v) && CarStopped(VTowSource[v]) && FieldCanService(p,v))
                ok=FieldTowRelease(VTowSource[v])!=0;
        } else if(!strcmp(action,"vf:assist") || !strcmp(action,"vf:charge")) {
            new target=!strcmp(action,"vf:charge") ? v:FieldTowTarget(p,v);
            if(target==v && CanDriveCar(p,v) && CarJobNear(p,v) && (VFieldBuild[v]==3 || ModCharger(v))) ok=BatteryCharge(p,false);
            else ok=FieldMobileService(p,v,target);
        }
    }
    HudNotice(p,ok?"Готово. Изменения сохранены.":"Проверь доступ, расстояние, свободное место и припасы.");
    return true;
}
