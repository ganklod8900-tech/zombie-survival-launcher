new CommandAt[MAX_PLAYERS],MenuRequestAt[MAX_PLAYERS];
stock ParsePeer(const value[]) {
    if(!value[0] || strlen(value)>2) return INVALID_PLAYER_ID;
    for(new i;value[i];i++) if(value[i]<'0' || value[i]>'9') return INVALID_PLAYER_ID;
    new p=strval(value);
    return p>=0 && p<MAX_PLAYERS ? p:INVALID_PLAYER_ID;
}
stock StrictCarPrice(const value[]) {
    if(!value[0] || strlen(value)>7) return -1;
    for(new i;value[i];i++) if(value[i]<'0' || value[i]>'9') return -1;
    new price=strval(value);return price<=1000000 ? price:-1;
}
stock bool:Token(const line[],&index,out[],size) {
    while(line[index] && line[index]<=32) index++;
    new n;
    while(line[index] && line[index]>32) {
        if(n<size-1) out[n++]=line[index];
        index++;
    }
    out[n]=0;
    return n>0;
}
stock FindItem(const name[]) {
    for(new i;i<ITEMS;i++) if(!strcmp(name,ItemNames[i],true)) return i;
    return -1;
}
stock Message(playerid,bool:ok) {
    return RussianChat(playerid,ok ? COLOR:BAD,ok ? "Действие принято.":"Действие недоступно. Проверь расстояние, доступ и припасы.");
}
public OnPlayerCommandText(playerid,cmdtext[]) {
    if(!Healthy || !Auth[playerid] || !Spawned[playerid]) return 1;
    if(!strfind(cmdtext,"/zsui ",true)) return HudProbeAccept(playerid,strval(cmdtext[6]),strfind(cmdtext," scene")>=6,strfind(cmdtext," scene2")>=6,strfind(cmdtext," scene3")>=6);
    if(!strcmp(cmdtext,"/uimenu",true)) {
        SetInterfaceMode(playerid,false);
        return TabletOpen(playerid);
    }
    new now=GetTickCount();
    if(!strcmp(cmdtext,"/menu",true) || !strcmp(cmdtext,"/interact",true)) {
        if(MenuRequestAt[playerid] && now-MenuRequestAt[playerid]<200) return 1;
        MenuRequestAt[playerid]=now;
        if(!strcmp(cmdtext,"/interact",true)) InteractionOpen(playerid);
        else if(IsTerminalOpen(playerid)) TerminalClose(playerid);
        else TabletOpen(playerid);
        return 1;
    }
    if(CommandAt[playerid] && now-CommandAt[playerid]<200) return 1;
    CommandAt[playerid]=now;
    new index,cmd[32],a[32],b[32],c[32];
    Token(cmdtext,index,cmd,sizeof cmd);
    Token(cmdtext,index,a,sizeof a);
    Token(cmdtext,index,b,sizeof b);
    Token(cmdtext,index,c,sizeof c);
    if(!strcmp(cmd,"/quickuse",true)) {
        HudNotice(playerid,FieldQuickUse(playerid,strval(a))?"Готово.":"Проверь здоровье, жажду и запасы.");
        return 1;
    }
    if(WVehicle[playerid] && strcmp(cmd,"/tune",true)) {
        RussianChat(playerid,COLOR,"Сначала закончи тюнинг или закрой мастерскую.");
        return 1;
    }
    if(!strcmp(cmd,"/r",true)) {
        if(strlen(cmdtext)>3) RadioTransmit(playerid,cmdtext[3]);
        else RussianChat(playerid,COLOR,"Дальность радио 300 м. С исправным передатчиком связь на всю карту.");
        return 1;
    }
    if(DownUntil[playerid] && strcmp(cmd,"/help",true) && strcmp(cmd,"/stats",true) && strcmp(cmd,"/bag",true) && strcmp(cmd,"/save",true) && strcmp(cmd,"/giveup",true)) {
        RussianChat(playerid,BAD,"Ты ранен. Попроси напарника о помощи. При переподключении отсчёт продолжится.");
        return 1;
    }
    if(!strcmp(cmd,"/tune",true)) {
        if(!strcmp(a,"cancel",true)) CancelWorkshop(playerid);
        else if(WVehicle[playerid]) ShowWorkshop(playerid);
        else Message(playerid,BeginWorkshop(playerid,NearestVehicle(playerid)));
        return 1;
    }
    if(!strcmp(cmd,"/lockpick",true)) {
        if(!strcmp(a,"craft",true)) Message(playerid,CraftLockpick(playerid));
        else {
            new msg[320];
            format(msg,sizeof msg,"Отмычки %d/5. Для изготовления в лагере нужны 2 лома, 1 деталь и инструменты.",LockpickCount(playerid));
            RussianChat(playerid,COLOR,msg);
        }
        return 1;
    }
    if(!strcmp(cmd,"/breakin",true) || !strcmp(cmd,"/keycraft",true)) {
        new car=NearestVehicle(playerid);
        if(car==INVALID_VEHICLE_ID) {HudNotice(playerid,"Подойди к машине.");return 1;}
        new job=!strcmp(cmd,"/keycraft",true)?2:VLocked[car]?1:3;
        if(!BeginCarJob(playerid,car,job)) {
            if(job==1 && !LockpickCount(playerid)) HudNotice(playerid,"Для замка нужна одна отмычка.");
            else if(job==2) HudNotice(playerid,"Нужны временное зажигание, инструменты, 2 детали и 2 лома.");
            else HudNotice(playerid,"Подойди пешком к остановившейся машине и проверь доступ.");
        }
        return 1;
    }
    if(!strcmp(cmd,"/rekey",true)) {
        Message(playerid,RekeyCar(playerid,NearestVehicle(playerid)));
        return 1;
    }
    if(!strcmp(cmd,"/keys",true)) {
        new v=NearestVehicle(playerid);
        if(!a[0]) ShowCarKeys(playerid,v);
        else if(!strcmp(a,"give",true)) Message(playerid,GiveCarKey(playerid,v,ParsePeer(b)));
        else if(!strcmp(a,"revokeaccount",true)) Message(playerid,RevokeCarKey(playerid,v,strval(b)));
        else Message(playerid,false);
        return 1;
    }
    if(!strcmp(cmd,"/garage",true)) {
        if(!a[0]) ShowGarage(playerid);
        else if(!strcmp(a,"store",true)) Message(playerid,GarageStore(playerid,NearestVehicle(playerid)));
        else if(!strcmp(a,"get",true)) Message(playerid,GarageGet(playerid,strval(b)));
        else if(!strcmp(a,"recover",true)) Message(playerid,GarageRecover(playerid,strval(b)));
        else if(!strcmp(a,"locate",true)) GarageLocate(playerid,strval(b));
        else Message(playerid,false);
        return 1;
    }
    if(!strcmp(cmd,"/caroffer",true)) {
        Message(playerid,OfferCar(playerid,NearestVehicle(playerid),ParsePeer(a),StrictCarPrice(b)));
        return 1;
    }
    if(!strcmp(cmd,"/acceptcar",true)) {
        Message(playerid,AcceptCar(playerid));
        return 1;
    }
    if(!strcmp(cmd,"/nav",true)) {
        if(!strcmp(a,"off",true)) {
            DisablePlayerCheckpoint(playerid);
            return 1;
        }
        new v=GetPlayerVehicleID(playerid);
        if(GetPlayerState(playerid)!=PLAYER_STATE_DRIVER || !VehicleID[v] || !VTune[v][7] || !CanDriveCar(playerid,v)) {
            RussianChat(playerid,BAD,"Установи навигатор в мастерской и сядь за руль своей машины.");
            return 1;
        }
        new n=strval(b);
        if(!strcmp(a,"evac",true)) FieldWaypoint(playerid,EvacPos[0],EvacPos[1],EvacPos[2],5.0);
        else if(!strcmp(a,"site",true) && b[0] && n>=0 && n<10) FieldWaypoint(playerid,Sites[n][0],Sites[n][1],Sites[n][2],5.0);
        else if(!strcmp(a,"shelter",true) && b[0] && n>=0 && n<3) FieldWaypoint(playerid,BasePos[n][0],BasePos[n][1],BasePos[n][2],5.0);
        else RussianChat(playerid,COLOR,"Выбери район, лагерь или эвакуацию на карте.");
        return 1;
    }
    if(!strcmp(cmd,"/district",true)) {
        if(!a[0]) {
            ShowDistricts(playerid);
        }
        else {
            new d=b[0] && strlen(b)==1 && b[0]>='0' && b[0]<='2' ? strval(b):-1;
            Message(playerid,DistrictAction(playerid,d,a));
        }
        return 1;
    }
    if(!strcmp(cmd,"/radio",true)) {
        if(!a[0]) ShowRadio(playerid);
        else Message(playerid,RadioAction(playerid,a));
        return 1;
    }
    if(!strcmp(cmd,"/evac",true)) {
        if(!a[0]) ShowEvacuation(playerid);
        else if(!strcmp(a,"donate",true)) Message(playerid,EvacDonate(playerid,FindItem(b),strval(c)));
        else if(!strcmp(a,"call",true)) Message(playerid,EvacCall(playerid));
        else if(!strcmp(a,"join",true)) Message(playerid,EvacJoin(playerid));
        else if(!strcmp(a,"board",true)) Message(playerid,EvacBoard(playerid));
        else Message(playerid,false);
        return 1;
    }
    if(!strcmp(cmd,"/upgrade",true)) {
        Message(playerid,UpgradeCar(playerid,NearestVehicle(playerid),UpgradeKind(a)));
        return 1;
    }
    if(!strcmp(cmd,"/battery",true)) {
        if(!a[0]) ShowBatteries(playerid);
        else if(!strcmp(a,"craft",true)) Message(playerid,BatteryCraft(playerid));
        else if(!strcmp(a,"charge",true)) Message(playerid,BatteryCharge(playerid));
        else if(!strcmp(a,"install",true) || !strcmp(a,"remove",true)) Message(playerid,BatteryCar(playerid,NearestVehicle(playerid),!strcmp(a,"remove",true)));
        else Message(playerid,false);
        return 1;
    }
    if(!strcmp(cmd,"/dropbag",true)) {
        Message(playerid,DropBag(playerid));
        return 1;
    }
    if(!strcmp(cmd,"/traces",true)) {
        ShowTraces(playerid);
        return 1;
    }
    if(!strcmp(cmd,"/trace",true)) {
        Message(playerid,!strcmp(a,"take",true) && TakeTrace(playerid,strval(b)));
        return 1;
    }
    if(!strcmp(cmd,"/note",true)) {
        new code=!strcmp(a,"danger",true) ? 0:!strcmp(a,"supplies",true) ? 1:!strcmp(a,"route",true) ? 2:-1;
        Message(playerid,LeaveNote(playerid,code));
        return 1;
    }
    if(!strcmp(cmd,"/world",true)) {
        ShowWorldRules(playerid);
        return 1;
    }
    if(!strcmp(cmd,"/role",true)) {
        if(!a[0]) {
            ShowRole(playerid);
            return 1;
        }
        new role=-1;
        if(!strcmp(a,"survivor",true)) role=0;
        if(!strcmp(a,"medic",true)) role=1;
        if(!strcmp(a,"mechanic",true)) role=2;
        if(!strcmp(a,"scout",true)) role=3;
        Message(playerid,SelectRole(playerid,role));
        return 1;
    }
    if(!strcmp(cmd,"/lure",true)) {
        Message(playerid,PlaceLure(playerid));
        return 1;
    }
    if(!strcmp(cmd,"/alarm",true)) {
        Message(playerid,ToggleAlarm(playerid));
        return 1;
    }
    if(!strcmp(cmd,"/event",true)) {
        if(!strcmp(a,"claim",true)) Message(playerid,ClaimWorldEvent(playerid));
        else ShowWorldEvent(playerid);
        return 1;
    }
    if(!strcmp(cmd,"/facility",true)) {
        new base=NearBase(playerid),kind=FacilityKind(b);
        if(!a[0] || !strcmp(a,"list",true)) {
            ShowFacilities(playerid);
            return 1;
        }
        if(GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT) {
            Message(playerid,false);
            return 1;
        }
        if(!strcmp(a,"build",true)) Message(playerid,FacilityBuild(playerid,base,kind));
        else if(!strcmp(a,"tend",true)) Message(playerid,FacilityTend(playerid,base));
        else if(!strcmp(a,"harvest",true)) Message(playerid,FacilityHarvest(playerid,base,kind));
        else Message(playerid,false);
        return 1;
    }
    if(!strcmp(cmd,"/aid",true)) {
        new peer=ParsePeer(b);
        if(!strcmp(a,"revive",true) || !strcmp(a,"bandage",true)) Message(playerid,BeginAid(playerid,peer,!strcmp(a,"bandage",true)));
        else if(!strcmp(a,"carry",true) || !strcmp(a,"load",true)) Message(playerid,CarryPlayer(playerid,peer,!strcmp(a,"load",true)));
        else if(!strcmp(a,"drop",true)) {
            DropCarried(playerid);
            RussianChat(playerid,COLOR,"Напарник опущен на землю.");
        }
        else RussianChat(playerid,COLOR,"В меню команды можно поднять, перевязать, перенести или погрузить напарника.");
        return 1;
    }
    if(!strcmp(cmd,"/help",true)) {ShowSurvivalHelp(playerid);return 1;}
    if(!strcmp(cmd,"/camps",true)) {ShowCamps(playerid);return 1;}
    if(!strcmp(cmd,"/camp",true)) {ShowCamp(playerid);return 1;}
    if(!strcmp(cmd,"/giveup",true)) {
        if(DownUntil[playerid]>gettime() && DownUntil[playerid]-gettime()<=75) SetPlayerHealth(playerid,0.0);
        else RussianChat(playerid,COLOR,"Возрождение доступно через 15 секунд после ранения. Применяется обычный штраф смерти.");
        return 1;
    }
    if(!strcmp(cmd,"/skills",true)) {
        ShowSkills(playerid);
        return 1;
    }
    if(!strcmp(cmd,"/wounds",true)) {
        ShowWounds(playerid);
        return 1;
    }
    if(!strcmp(cmd,"/recipes",true)) {
        RussianChat(playerid,COLOR,"Для изготовления оружия нужен лагерь с включённым генератором и верстаком.");
        RussianChat(playerid,COLOR,"Рецепты: бинт — 2 ткани, шина — 2 дерева и ткань. Остальные рецепты есть в планшете.");
        return 1;
    }
    if(!strcmp(cmd,"/craft",true)) {
        new recipe=FindRecipe(a);
        if(GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT || (recipe>=2 && !PoweredWorkshop(playerid))) {
            Message(playerid,false);
            return 1;
        }
        Message(playerid,Craft(playerid,recipe));
        return 1;
    }
    if(!strcmp(cmd,"/save",true)) {
        new bool:ok=SavePlayer(playerid);
        if(ok && LastVehicle[playerid]>0 && VehicleID[LastVehicle[playerid]]) ok=SaveVehicle(LastVehicle[playerid]);
        Message(playerid,ok);
        return 1;
    }
    if(!strcmp(cmd,"/stats",true)) {
        new msg[320];
        format(msg,sizeof msg,"Account #%d | health %.1f | food %.1f | water %.1f | infection %.1f | $%d | revision %d",Account[playerid],HP[playerid],Hunger[playerid],Thirst[playerid],Infection[playerid],Cash[playerid],Revision[playerid]);
        RussianChat(playerid,COLOR,msg);
        return 1;
    }
    if(!strcmp(cmd,"/bag",true)) {
        new msg[320];
        for(new i;i<ITEMS;i++) {
            format(msg,sizeof msg,"%s: %d",ItemNames[i],ItemQty(playerid,i));
            RussianChat(playerid,COLOR,msg);
        }
        return 1;
    }
    if(!strcmp(cmd,"/buy",true)) {
        Message(playerid,NearBase(playerid)>0 && Buy(playerid,FindItem(a)));
        return 1;
    }
    if(!strcmp(cmd,"/use",true)) {
        Message(playerid,Consume(playerid,FindItem(a)));
        return 1;
    }
    if(!strcmp(cmd,"/trunk",true) || !strcmp(cmd,"/stash",true)) {
        new bool:vehicle=!strcmp(cmd,"/trunk",true),target=vehicle ? NearestVehicle(playerid):NearBase(playerid);
        if(vehicle && target!=INVALID_VEHICLE_ID && !CanUseCarTrunk(playerid,target)) {
            Message(playerid,false);
            return 1;
        }
        if((vehicle && target!=INVALID_VEHICLE_ID) || (!vehicle && target>0)) {
            if(!a[0] || !strcmp(a,"list",true)) {
                new q[240];
                if(vehicle) format(q,sizeof q,"SELECT item,qty FROM vehicle_cargo WHERE vehicle_id=%d AND qty>0;",VehicleID[target]);
                else format(q,sizeof q,"SELECT item,qty FROM base_cargo WHERE base_id=%d AND qty>0;",target);
                new DBResult:r=DB_ExecuteQuery(Database,q);
                for(new i,n=DB_GetRowCount(r);i<n;i++) {
                    new msg[320];
                    format(msg,sizeof msg,"%s: %d",ItemNames[DB_GetFieldInt(r,0)],DB_GetFieldInt(r,1));
                    RussianChat(playerid,COLOR,msg);
                    DB_SelectNextRow(r);
                }
                DB_FreeResultSet(r);
                return 1;
            }
        }
        if((vehicle && target==INVALID_VEHICLE_ID) || (!vehicle && target==0) || (strcmp(a,"put",true) && strcmp(a,"take",true))) {
            Message(playerid,false);
            return 1;
        }
        Message(playerid,Transfer(playerid,vehicle,target,FindItem(b),strval(c),!strcmp(a,"take",true)));
        return 1;
    }
    if(!strcmp(cmd,"/claimcar",true) || !strcmp(cmd,"/lock",true) || !strcmp(cmd,"/refuel",true) || !strcmp(cmd,"/repair",true)) {
        new v=NearestVehicle(playerid);
        if(!strcmp(cmd,"/claimcar",true)) {
            Message(playerid,BeginCarJob(playerid,v,2));
            return 1;
        }
        if(!strcmp(cmd,"/repair",true)) {
            Message(playerid,PrepareRepair(playerid,v));
            return 1;
        }
        Message(playerid,VehicleAction(playerid,v,!strcmp(cmd,"/claimcar",true) ? "claim":!strcmp(cmd,"/lock",true) ? "lock":!strcmp(cmd,"/refuel",true) ? "refuel":"repair"));
        return 1;
    }
    if(!strcmp(cmd,"/car",true)) {
        new v=NearestVehicle(playerid);
        if(v!=INVALID_VEHICLE_ID) {
            new msg[320];
            format(msg,sizeof msg,"Машина №%d · хозяин №%d · груз %d · топливо %.1f · двигатель %.1f · заряд %.1f · замок %d",VehicleID[v],VOwner[v],VehicleCapacity(v),VFuel[v],VEngine[v],VBattery[v],_:VLocked[v]);
            RussianChat(playerid,COLOR,msg);
            format(msg,sizeof msg,"Upgrades: rack %d | radiator %d | muffler %d",VMods[v][0],VMods[v][1],VMods[v][2]);
            RussianChat(playerid,COLOR,msg);
        }
        return 1;
    }
    if(!strcmp(cmd,"/engine",true)) {
        if(GetPlayerState(playerid)==PLAYER_STATE_DRIVER) {
            new v=GetPlayerVehicleID(playerid);
            if(VehicleID[v] && VFuel[v]>0.0 && VEngine[v]>0.0 && VBattery[v]>0.0 && CanDriveCar(playerid,v)) {
                new engine,lights,alarm,doors,bonnet,boot,objective;
                GetVehicleParamsEx(v,engine,lights,alarm,doors,bonnet,boot,objective);
                SetVehicleParamsEx(v,engine==1 ? 0:1,lights,alarm,doors,bonnet,boot,objective);
            }
        }
        return 1;
    }
    if(!strcmp(cmd,"/build",true)) {
        Message(playerid,(!strcmp(a,"wood",true) || !strcmp(a,"metal",true)) && Build(playerid,!strcmp(a,"metal",true)));
        return 1;
    }
    if(!strcmp(cmd,"/generator",true)) {
        Message(playerid,GeneratorAction(playerid,a));
        return 1;
    }
    if(!strcmp(cmd,"/search",true)) {
        if(GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT || GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0) return 1;
        for(new s;s<10;s++) if(IsPlayerInRangeOfPoint(playerid,6.0,Sites[s][0],Sites[s][1],Sites[s][2])) {
            Search[playerid]=s;
            SearchStarted[playerid]=gettime();
            RussianChat(playerid,COLOR,"Обыск займёт 5 секунд, у разведчика 3. Движение или урон прервут обыск.");
            EmitNoise(100+playerid,Sites[s][0],Sites[s][1],Sites[s][2],Role[playerid]==3 ? 35.0:60.0,6);
            return 1;
        }
        RussianChat(playerid,COLOR,"Рядом нет припасов. Найди точку в меню карты.");
        return 1;
    }
    if(!strcmp(cmd,"/sites",true)) {
        ShowExpeditions(playerid);
        return 1;
    }
    RussianChat(playerid,COLOR,"Неизвестная команда. Открой справочник в планшете.");
    return 1;
}
