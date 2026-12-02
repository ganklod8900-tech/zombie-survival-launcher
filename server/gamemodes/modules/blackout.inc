#define BLACKOUT_PAGE 72
#define BLACKOUT_ROUTES 73
#define BLACKOUT_POWER 74
#define BLACKOUT_LAMPS 75
#define GRID_GATE 1
#define GRID_MEDIC 2
#define GRID_WORKSHOP 4
#define GRID_PERIMETER 8
#define BLACKOUT_MILL 9
#define BLACKOUT_TUNNEL 10
#define BLACKOUT_CARGO 12

enum E_BLACKOUT_SITE { BName[65], BHint[105], BRegion, BKind, Float:BX, Float:BY, Float:BAngle };
new const BlackoutSites[][E_BLACKOUT_SITE]={
    {"Больничный квартал","Аптека, двор скорой и служебный вход",0,0,1160.0,-1340.0,90.0},
    {"Карантинная развязка","Магистраль и пешеходный обход через дворы",0,1,1533.0,-1670.0,0.0},
    {"Портовый терминал","Запчасти за грузовыми воротами; береговой обход",1,2,-1830.0,-140.0,0.0},
    {"Ремонтные боксы доков","Склад деталей и короткий выезд на юг",1,3,-1949.0,-480.0,0.0},
    {"Служебный район Вегаса","Распредщит и торговый двор за главной улицей",2,3,1720.0,1440.0,0.0},
    {"Эвакуационный квартал","Электроника и припасы у закрытого проезда",2,0,2358.0,2140.0,90.0},
    {"Станция связи","Высокая точка и грузы за блокпостом",3,1,185.0,1790.0,90.0},
    {"Аварийный аэродром","Запчасти, канистры и ремонтная площадка",3,3,315.0,2490.0,90.0},
    {"Лесной пост","Тихий маршрут к лечебному пункту",4,4,-2250.0,-2255.0,45.0},
    {"Лесопилка Энджел-Пайн","Забрать генератор для лагерной сети",4,4,-2190.0,-2368.0,32.0},
    {"Тёмный проезд","Объезд по лесному посту; аварийный фонарь у щита",4,5,-2180.0,-2288.0,0.0},
    {"Полевой медпункт","Вход со двора, запасы первой помощи",4,0,-2230.0,-2365.0,90.0},
    {"Сервисная площадка","Вход на испытательный маршрут Энджел-Пайн",4,3,-2201.0,-2350.0,0.0},
    {"Эвакуационная колонна","Раздаточный лагерь у фургонов и медзапас",0,0,2039.0,-1733.0,90.0},
    {"Карантинный двор Гэнтона","Развилка у дворов и тихая точка для пеших",0,1,2142.0,-1839.0,90.0},
    {"Прибрежный обход доков","Въезд между контейнерами и ремонтными складами",1,2,-2144.0,-610.0,90.0},
    {"Ремонтный терминал порта","Зона отстоя транспорта и тяжёлые детали",1,2,-1678.0,80.0,0.0},
    {"Складские ворота Вегаса","Служебная площадка за блокпостом",2,3,2468.0,1220.0,0.0},
    {"Западная развязка Вегаса","Коридор вдоль бетонных заграждений",2,1,1929.0,935.0,0.0},
    {"Пустынный топливный пост","Остановка колонн, запас топлива и объезд",3,3,65.0,1175.0,90.0},
    {"Северная ремонтная станция","Экспедиционные машины и запчасти",3,3,-565.0,2570.0,90.0},
    {"Западная ферма","Полевой привал на альтернативной лесной дороге",4,4,-2370.0,-2180.0,0.0},
    {"Лесная стоянка","Запас продуктов перед горным перегоном",4,4,-1290.0,-1010.0,0.0}
};
new const GridNames[][]={"Ворота","Медпункт","Мастерская","Периметр"};
new Float:BlackoutZ[sizeof BlackoutSites];
new bool:BlackoutReady[sizeof BlackoutSites],BlackoutObject[sizeof BlackoutSites];
new BlackoutMask[3],BlackoutCamp[3][4],BlackoutGate;
new BlackoutGenerator,BlackoutHolder,BlackoutLease,BlackoutVehicle,BlackoutClear,BlackoutStorm,BlackoutPort;
new BlackoutDistrictLamp[5];
new Float:BlackoutPanel[3][3];

stock BlackoutHour() {return (gettime()/180)%24;}
stock bool:BlackoutNight(hour) {return hour>=21 || hour<6;}
stock BlackoutWeather(region,step) {
    new const weather[5][4]={{0,4,8,3},{6,9,8,7},{11,12,16,10},{17,18,19,17},{13,15,16,14}};
    return weather[region][step];
}
stock BlackoutProp(model,Float:x,Float:y,Float:dz,Float:angle,Float:base,bool:road=false) {
    new Float:z;
    if(!TerrainWalkable(x,y,z) || floatabs(z-base)>4.0 || (!road && !RoadSceneryClear(x,y,z,4.5))) return INVALID_OBJECT_ID;
    return CreateObject(model,x,y,z+dz,0.0,0.0,angle,180.0);
}
stock BlackoutScene(s) {
    new Float:x=BlackoutSites[s][BX],Float:y=BlackoutSites[s][BY],Float:a=BlackoutSites[s][BAngle],Float:z=BlackoutZ[s];
    new Float:dx=floatsin(a,degrees),Float:dy=floatcos(a,degrees);
    new const models[][5]={{3243,2146,1432,3594,1459},{1459,12957,3243,2068,1238},
        {2932,2935,964,937,2068},{937,964,1217,2146,1459},{839,837,3243,1442,1432},{1459,3594,1370,1228,1238}};
    new kind=BlackoutSites[s][BKind];
    for(new i;i<10;i++) {
        new Float:side=i<5?14.0:-14.0,Float:along=(float(i%5)-2.0)*6.5;
        new object=BlackoutProp(models[kind][i%5],x+dy*side+dx*along,y-dx*side+dy*along,0.45,a+float(i%3)*12.0,z);
        new const tone[]={0xFFE2D5BD,0xFFD5C5AE,0xFFD0D8D6,0xFFDED3B7,0xFFCCD9BE,0xFFCED1C5};
        if(IsValidObject(object) && i%2==0) SetObjectMaterial(object,0,-1,"none","none",tone[kind]);
    }
    new label[175];format(label,sizeof label,"%s\n%s",BlackoutSites[s][BName],BlackoutSites[s][BHint]);
    RussianLabel(label,0xE6BF81FF,x,y,z+1.5,30.0,0);
    return 1;
}
stock BlackoutRead() {
    BlackoutGenerator=Scalar("SELECT value+0 FROM world_state WHERE key='blackout_generator';");
    BlackoutHolder=Scalar("SELECT value+0 FROM world_state WHERE key='blackout_holder';");
    BlackoutVehicle=Scalar("SELECT value+0 FROM world_state WHERE key='blackout_vehicle';");
    BlackoutLease=Scalar("SELECT value+0 FROM world_state WHERE key='blackout_lease';");
    BlackoutClear=Scalar("SELECT value+0 FROM world_state WHERE key='blackout_clear';");
    BlackoutPort=Scalar("SELECT value+0 FROM world_state WHERE key='blackout_port';");
    new q[135];
    for(new c;c<3;c++) {
        format(q,sizeof q,"SELECT value+0 FROM world_state WHERE key='blackout_circuit%d';",c);
        BlackoutMask[c]=Scalar(q);
        if(BlackoutMask[c]<0 || BlackoutMask[c]>15) return false;
    }
    return BlackoutGenerator>=0 && BlackoutGenerator<=2;
}
stock BlackoutRefresh() {
    new now=gettime(),storm=now/3600,active=ClimateStep==2 && storm!=BlackoutClear;
    if(BlackoutStorm!=active || (active && !IsValidObject(BlackoutGate))) {
        if(IsValidObject(BlackoutGate)) DestroyObject(BlackoutGate);
        BlackoutGate=INVALID_OBJECT_ID;BlackoutStorm=active;
        if(active && BlackoutReady[BLACKOUT_TUNNEL]) BlackoutGate=BlackoutProp(1459,BlackoutSites[BLACKOUT_TUNNEL][BX],
            BlackoutSites[BLACKOUT_TUNNEL][BY],0.6,90.0,BlackoutZ[BLACKOUT_TUNNEL],true);
    }
    if(BlackoutReady[2] && !BlackoutPort && !IsValidObject(BlackoutObject[2])) {
        new Float:x=BlackoutSites[2][BX]+9.0,Float:y=BlackoutSites[2][BY];
        BlackoutObject[2]=BlackoutProp(980,x,y,2.8,90.0,BlackoutZ[2],true);
    } else if(BlackoutPort && IsValidObject(BlackoutObject[2])) {
        DestroyObject(BlackoutObject[2]);BlackoutObject[2]=INVALID_OBJECT_ID;
    }
    new const anchors[]={1,2,4,7,10},camps[]={0,1,2,2,1};
    for(new r;r<5;r++) {
        new site=anchors[r],object=BlackoutDistrictLamp[r];
        new bool:lit=BlackoutReady[site] && (r==1?BlackoutPort!=0:BlackoutCircuit(camps[r],GRID_PERIMETER));
        if(lit && !IsValidObject(object))
            BlackoutDistrictLamp[r]=BlackoutProp(1294,BlackoutSites[site][BX]+10.0,BlackoutSites[site][BY]-7.0,0.0,90.0,BlackoutZ[site]);
        else if(!lit && IsValidObject(object)) {DestroyObject(object);BlackoutDistrictLamp[r]=INVALID_OBJECT_ID;}
    }
    for(new c;c<3;c++) {
        for(new j;j<4;j++) {
            new bool:lit=BlackoutCircuit(c,1<<j),object=BlackoutCamp[c][j];
            if(lit && !IsValidObject(object)) {
                new Float:x=BlackoutPanel[c][0]+float(j)*6.0,Float:y=BlackoutPanel[c][1]+7.0;
                if(j==0) {x=CampGateX[c]+6.0;y=CampGateY[c]+4.0;}
                if(j==3) {x=CampPos[c][0]+CampHalfSize[c][0]-7.0;y=CampPos[c][1]+6.0;}
                new Float:z=CampWallGround(c,x,y);
                BlackoutCamp[c][j]=CreateObject(j==3?3877:1294,x,y,z,0.0,0.0,90.0,180.0);
            } else if(!lit && IsValidObject(object)) {
                DestroyObject(object);BlackoutCamp[c][j]=INVALID_OBJECT_ID;
            }
        }
    }
}
stock bool:BlackoutLine(c,bit) {
    return c>=0 && c<3 && (BlackoutMask[c]&bit)!=0;
}
stock bool:BlackoutCircuit(c,bit) {
    return BlackoutLine(c,bit) && !GridOff && BasePowered[c];
}
stock bool:BlackoutLoad() {
    if(!SQL("INSERT OR IGNORE INTO world_state(key,value) VALUES('blackout_generator','0'),('blackout_holder','0'),('blackout_lease','0'),('blackout_vehicle','0'),('blackout_clear','0'),('blackout_port','0'),('blackout_circuit0','15'),('blackout_circuit1','15'),('blackout_circuit2','15');") || !BlackoutRead()) return false;
    BlackoutGate=INVALID_OBJECT_ID;
    for(new s;s<sizeof BlackoutSites;s++) {
        BlackoutObject[s]=INVALID_OBJECT_ID;
        BlackoutReady[s]=TerrainWalkable(BlackoutSites[s][BX],BlackoutSites[s][BY],BlackoutZ[s]);
        if(BlackoutReady[s]) {
            BlackoutScene(s);
            if(s==0) BlackoutZ[s]=LWRaidEntry[0][2]-0.9;
        }
    }
    for(new c;c<3;c++) {
        new Float:x=CampPos[c][0]+6.0,Float:y=CampPos[c][1]+14.0,Float:z=CampWallGround(c,x,y);
        BlackoutPanel[c][0]=x;BlackoutPanel[c][1]=y;BlackoutPanel[c][2]=z+0.9;
        CreateObject(964,x,y,z,0.0,0.0,0.0,160.0);
        RussianLabel("Распредщит лагеря · Alt",0xF6CD7AFF,x,y,z+1.2,18.0,0);
        for(new j;j<4;j++) BlackoutCamp[c][j]=INVALID_OBJECT_ID;
    }
    for(new r;r<5;r++) BlackoutDistrictLamp[r]=INVALID_OBJECT_ID;
    if(BlackoutReady[BLACKOUT_TUNNEL]) BlackoutTunnel();
    new points;
    for(new s;s<sizeof BlackoutSites;s++) if(BlackoutReady[s]) points++;
    printf("ZS BLACKOUT MAP: %d of %d destinations on valid terrain",points,sizeof BlackoutSites);
    BlackoutRefresh();
    return true;
}
stock BlackoutTunnel() {
    new Float:x=BlackoutSites[BLACKOUT_TUNNEL][BX],Float:y=BlackoutSites[BLACKOUT_TUNNEL][BY],Float:z=BlackoutZ[BLACKOUT_TUNNEL];
    for(new i=-1;i<=1;i++) {
        new Float:segment=y+float(i)*9.0;
        CreateObject(19379,x,segment,z+4.5,0.0,90.0,0.0,135.0);
        CreateObject(19450,x-5.0,segment,z+2.2,0.0,0.0,0.0,135.0);
        CreateObject(19450,x+5.0,segment,z+2.2,0.0,0.0,0.0,135.0);
    }
    return 1;
}
stock BlackoutFuelTick() {
    new q[510];
    for(new c;c<3;c++) if(BasePowered[c]) {
        new Float:load=0.13;
        if(BlackoutLine(c,GRID_GATE)) load+=0.03;
        if(BlackoutLine(c,GRID_MEDIC)) load+=0.025;
        if(BlackoutLine(c,GRID_WORKSHOP)) load+=0.045;
        if(BlackoutLine(c,GRID_PERIMETER)) load+=0.048;
        format(q,sizeof q,"UPDATE bases SET fuel=MAX(0,fuel-%.4f),power=CASE WHEN fuel<=%.4f THEN 0 ELSE 1 END WHERE id=%d AND power=1;",load,load,c+1);
        if(!SQL(q)) return 0;
    }
    RefreshGenerators();BlackoutRefresh();
    return 1;
}
stock BlackoutNear(p,&kind,&id,&stamp,&Float:best) {
    for(new c;c<3;c++) if(InteractionCandidate(p,BlackoutPanel[c][0],BlackoutPanel[c][1],BlackoutPanel[c][2],4.0,best)) {kind=14;id=c;stamp=0;}
    for(new s;s<sizeof BlackoutSites;s++) if(BlackoutReady[s] && InteractionCandidate(p,BlackoutSites[s][BX],BlackoutSites[s][BY],BlackoutZ[s]+0.9,4.0,best)) {kind=15;id=s;stamp=0;}
}
stock bool:BlackoutSet(const key[],value) {
    new q[150];format(q,sizeof q,"UPDATE world_state SET value='%d' WHERE key='blackout_%s';",value,key);
    return SQL(q) && Scalar("SELECT changes();")==1;
}
stock BlackoutCargoSpace(v) {
    return BlackoutGenerator==1 && BlackoutLease>gettime() && BlackoutVehicle==VehicleID[v] ? BLACKOUT_CARGO:0;
}
stock WorldCargoSpace(v) {return NightTrunkSpace(v)+BlackoutCargoSpace(v);}
stock bool:BlackoutCargoReserved() {
    if(BlackoutGenerator!=1 || BlackoutLease<=gettime()) return false;
    new q[140];format(q,sizeof q,"SELECT count(*) FROM vehicles WHERE id=%d AND destroyed=0;",BlackoutVehicle);
    return Scalar(q)==1;
}
stock BlackoutSupplyCar(p) {
    new v=NearestVehicle(p);
    if(v==INVALID_VEHICLE_ID || VDead[v] || !CarStopped(v) || !CanUseCarTrunk(p,v)) return INVALID_VEHICLE_ID;
    return v;
}
stock bool:BlackoutDeliveryCar(p) {
    new v=CarByID(BlackoutVehicle);
    new Float:x,Float:y,Float:z;
    return v!=INVALID_VEHICLE_ID && World[p]==0 && GetVehicleVirtualWorld(v)==0 && !VDead[v] &&
        CanUseCarTrunk(p,v) && CarStopped(v) && GetVehiclePos(v,x,y,z) && IsPlayerInRangeOfPoint(p,38.0,x,y,z);
}
stock bool:BlackoutLootStage(p,id) {
    new q[280],now=gettime();
    format(q,sizeof q,"INSERT INTO world_state(key,value) VALUES('blackout_cache%d','%d') ON CONFLICT(key) DO UPDATE SET value=excluded.value WHERE value+0<=%d;",
        id,now+1200,now);
    new const supply[sizeof BlackoutSites]={2,10,7,7,8,4,4,4,0,5,6,2,7,2,10,7,7,8,6,4,7,5,0};
    return SQL(q) && Scalar("SELECT changes();")==1 && BagSize(p)<20 && Grant(p,supply[id],1);
}
stock bool:BlackoutChange(p,op,id) {
    if(!InteractionValid(p) || id!=InteractionID[p] || DownUntil[p]) return false;
    new kind=InteractionKind[p];
    if(kind!=14 && kind!=15) return false;
    if(op==9 && kind==15) {
        if(id==0) return RaidEnter(p,0,false);
        if(id==3 || id==2 && BlackoutPort) return RaidEnter(p,2,false);
        if(id==7) return RaidEnter(p,3,false);
        return false;
    }
    new now=gettime(),q[250],changedVehicle;
    if(!BeginPlayer(p)) return false;
    switch(op) {
        case 0,1,2,3: {
            if(kind!=14 || PlayerCamp(p)!=id) return Rollback();
            format(q,sizeof q,"UPDATE world_state SET value='%d' WHERE key='blackout_circuit%d';",BlackoutMask[id]^(1<<op),id);
            if(!SQL(q)) return Rollback();
        }
        case 4: {
            new v=BlackoutSupplyCar(p);
            if(kind!=15 || id!=BLACKOUT_MILL || BlackoutGenerator==2 || BlackoutCargoReserved() ||
                ItemQty(p,8)<1 || v==INVALID_VEHICLE_ID) return Rollback();
            format(q,sizeof q,"SELECT COALESCE(sum(qty),0) FROM vehicle_cargo WHERE vehicle_id=%d;",VehicleID[v]);
            if(Scalar(q)+WorldCargoSpace(v)+BLACKOUT_CARGO>VehicleCapacity(v) || !SnapshotVehicle(v) ||
                !BlackoutSet("generator",1) || !BlackoutSet("holder",Account[p]) || !BlackoutSet("lease",now+1800) ||
                !BlackoutSet("vehicle",VehicleID[v])) return Rollback();
            changedVehicle=v;
        }
        case 5: {
            if(kind!=14 || id!=1 || BlackoutGenerator!=1 || BlackoutHolder!=Account[p] || BlackoutLease<=now || !BlackoutDeliveryCar(p) || !Spend(p,4,1) ||
                !BlackoutSet("generator",2) || !BlackoutSet("holder",0) || !BlackoutSet("lease",0) || !BlackoutSet("vehicle",0) ||
                !SQL("UPDATE bases SET generator=1,power=1,fuel=MIN(100,fuel+25) WHERE id=2;")) return Rollback();
        }
        case 6: {
            if(kind!=15 || id!=BLACKOUT_TUNNEL || !BlackoutStorm || ItemQty(p,8)<1 || !Spend(p,6,1) || !BlackoutSet("clear",now/3600)) return Rollback();
        }
        case 7: {
            if(kind!=15 || id!=2 || BlackoutPort || ItemQty(p,8)<1 || !Spend(p,7,1) || !Spend(p,4,1) || !BlackoutSet("port",1)) return Rollback();
        }
        case 8:if(kind!=15 || !BlackoutLootStage(p,id)) return Rollback();
        default:return Rollback();
    }
    if(!CommitPlayer(p,"blackout_world")) return Rollback();
    if(changedVehicle) {VRevision[changedVehicle]++;ModMarkSaved(changedVehicle);}
    if(!BlackoutRead()) return false;
    RefreshGenerators();BlackoutRefresh();
    return true;
}
stock BlackoutTargetCards(p,kind,id) {
    new action[44],line[160];
    if(kind==14) {
        TerminalHeader(p,"Распредщит лагеря");
        for(new j;j<4;j++) {
            format(action,sizeof action,"blackout:do:%d:%d",j,id);
            format(line,sizeof line,"%s · %s",BlackoutMask[id]&(1<<j)?"линия подключена":"линия отключена",
                BlackoutCircuit(id,1<<j)?"есть питание":"без питания");
            TerminalCard(p,j,GridNames[j],line,action);
        }
        if(id==1 && BlackoutGenerator==1 && BlackoutHolder==Account[p])
            TerminalCard(p,4,"Подключить генератор","Нужна одна канистра топлива","blackout:do:5:1");
        return 1;
    }
    TerminalHeader(p,BlackoutSites[id][BName]);
    if(id==BLACKOUT_MILL && BlackoutGenerator!=2)
        TerminalCard(p,0,"Взять генератор","Инструменты и 12 мест в багажнике машины рядом","blackout:do:4:9");
    if(id==BLACKOUT_TUNNEL && BlackoutStorm)
        TerminalCard(p,0,"Расчистить проезд","Инструменты и 1 лом · до следующего перекрытия","blackout:do:6:10");
    if(id==2 && !BlackoutPort)
        TerminalCard(p,0,"Запитать грузовые ворота","Инструменты, 1 деталь и 1 канистра","blackout:do:7:2");
    format(action,sizeof action,"blackout:do:8:%d",id);
    TerminalCard(p,2,"Обыскать местный запас","Общий запас снова доступен через 20 минут",action);
    if(id==0 || id==3 || id==7 || id==2 && BlackoutPort) {
        format(action,sizeof action,"blackout:do:9:%d",id);
        TerminalCard(p,3,"Войти внутрь","Совместная вылазка с отдельными припасами",action);
    }
    TerminalCard(p,1,"Маршруты и места",BlackoutSites[id][BHint],"page:72");
    return 1;
}
stock BlackoutCards(p,page) {
    if(page==BLACKOUT_LAMPS) {
        TerminalHeader(p,"Фары и прожектор");
        TerminalCard(p,0,"Выключить фары","Сохраняет заряд на стоянке","blackout:lamp:0");
        TerminalCard(p,1,"Ближний свет","Обычный режим для ночной дороги","blackout:lamp:1");
        TerminalCard(p,2,"Дальний свет","Сильнее заметен заражённым","blackout:lamp:2");
        TerminalCard(p,3,"Рабочий прожектор","Эвакуатор или экспедиционные фары","blackout:lamp:3");
    } else if(page==BLACKOUT_PAGE) {
        TerminalHeader(p,"Штат после отключения");
        for(new r;r<5;r++) {
            new action[44];format(action,sizeof action,"blackout:region:%d",r);
            TerminalCard(p,r,RegionNames[r],RegionGuide[r],action);
        }
        TerminalCard(p,5,"Генератор Энджел-Пайн",BlackoutGenerator==2?"Подключён к лагерю":BlackoutCargoReserved()?"В пути к лагерю":"На лесопилке",
            BlackoutCargoReserved() && BlackoutHolder==Account[p]?"blackout:camp:1":"blackout:mark:9");
        TerminalCard(p,6,"Сетевой щит лагеря","Ворота, медицина, мастерская и периметр","page:74");
    } else if(page==BLACKOUT_POWER) {
        TerminalHeader(p,"Питание лагерей");
        for(new c;c<3;c++) {
            new action[44],line[115];format(action,sizeof action,"blackout:camp:%d",c);
            format(line,sizeof line,"%s · %.0f%% топлива · выбери, чтобы отметить щит",BasePowered[c] && !GridOff?"питание есть":"обесточено",BaseFuel[c]);
            TerminalCard(p,c,CampNames[c],line,action);
        }
    } else {
        new r=FieldRegionSelected[p],row;
        TerminalHeader(p,RegionNames[r]);
        for(new s;s<sizeof BlackoutSites;s++) if(BlackoutReady[s] && BlackoutSites[s][BRegion]==r) {
            new action[44];format(action,sizeof action,"blackout:mark:%d",s);
            TerminalCard(p,row++,BlackoutSites[s][BName],BlackoutSites[s][BHint],action);
        }
        TerminalCard(p,row,"Основной маршрут и обход","Отдельные дороги для транспорта и пешей группы","page:49");
    }
    return 1;
}
stock bool:BlackoutAction(p,const action[]) {
    if(strfind(action,"blackout:")!=0) return false;
    if(!strfind(action,"blackout:lamp:")) {
        new v=GetPlayerVehicleID(p),mode=strval(action[14]);
        if(v>0 && v<MAX_VEHICLES && VehicleID[v] && !VDead[v]) {
            new bool:ok=BlackoutLamp(p,v,mode);
            TerminalClose(p);
            HudNotice(p,ok?"Режим фар переключён.":"Проверь заряд, фары и оснащение машины.");
        }
    } else if(!strfind(action,"blackout:do:")) {
        new op=strval(action[12]),colon=strfind(action,":",false,12);
        if(colon>=0) {
            new id=strval(action[colon+1]);
            new bool:ok=BlackoutChange(p,op,id);
            TerminalClose(p);
            HudNotice(p,ok?"Изменение сохранено.":"Действие недоступно. Проверь припасы и подойди к щиту.");
        }
    } else if(!strfind(action,"blackout:region:")) {
        new r=strval(action[16]);if(r>=0 && r<5) {FieldRegionSelected[p]=r;TerminalShow(p,BLACKOUT_ROUTES);}
    } else if(World[p]==0 && Inside[p]==0) {
        if(!strfind(action,"blackout:mark:")) {
            new s=strval(action[14]);if(s>=0 && s<sizeof BlackoutSites && BlackoutReady[s]) {
                TerminalClose(p);FieldWaypoint(p,BlackoutSites[s][BX],BlackoutSites[s][BY],BlackoutZ[s]+0.9,4.0,BlackoutSites[s][BName]);
            }
        } else if(!strfind(action,"blackout:camp:")) {
            new c=strval(action[14]);if(c>=0 && c<3) {
                TerminalClose(p);
                if(PlayerCamp(p)!=c) MarkCampEntrance(p,c);
                else FieldWaypoint(p,BlackoutPanel[c][0],BlackoutPanel[c][1],BlackoutPanel[c][2],3.0,"Распредщит лагеря");
            }
        }
    }
    return true;
}

new BlackoutHeadlamp[MAX_VEHICLES],BlackoutHeadlampID[MAX_VEHICLES];
new PlayerText:BlackoutAtmosphere[MAX_PLAYERS];
new BlackoutAtmosphereCode[MAX_PLAYERS];

stock BlackoutVehicleReset(v) {
    BlackoutHeadlamp[v]=0;BlackoutHeadlampID[v]=0;
}
stock bool:BlackoutLampWorks(v) {
    new VEHICLE_PANEL_STATUS:panels,VEHICLE_DOOR_STATUS:doors,VEHICLE_LIGHT_STATUS:lights,VEHICLE_TYRE_STATUS:tyres;
    return VBattery[v]>0.0 && GetVehicleDamageStatus(v,panels,doors,lights,tyres) && (_:lights&5)!=5;
}
stock bool:BlackoutLamp(p,v,mode) {
    if(GetPlayerVehicleID(p)!=v || GetPlayerVehicleSeat(p)!=0 || !CanDriveCar(p,v) || mode<0 || mode>3 ||
        (mode && !BlackoutLampWorks(v)) || (mode==3 && VModel[v]!=525 && !ModEquipped(v,PART_LIGHT))) return false;
    BlackoutHeadlamp[v]=mode;BlackoutHeadlampID[v]=VehicleID[v];
    ModApplyLights(v,mode!=0);
    return true;
}
stock BlackoutVehicleTick() {
    for(new v=1;v<MAX_VEHICLES;v++) if(BlackoutHeadlamp[v]) {
        if(!VehicleID[v] || VDead[v] || VehicleID[v]!=BlackoutHeadlampID[v] || !IsValidVehicle(v)) {
            BlackoutVehicleReset(v);
            continue;
        }
        new e,l,a,d,b,t,o;
        GetVehicleParamsEx(v,e,l,a,d,b,t,o);
        if(e!=1) {
            VBattery[v]-=float(BlackoutHeadlamp[v])*0.035*ModBatteryRate(v);
            if(VBattery[v]<0.0) VBattery[v]=0.0;
        }
        if(!BlackoutLampWorks(v)) {
            ModApplyLights(v,false);
            BlackoutVehicleReset(v);
        } else if(l!=1) ModApplyLights(v,true);
    }
}
stock Float:BlackoutVision(p,Float:range,bool:night) {
    new Float:x,Float:y,Float:z;GetPlayerPos(p,x,y,z);
    new weather=BlackoutWeather(RegionAt(x,y),ClimateStep);
    if(weather==8 || weather==9 || weather==16 || weather==19) range*=0.87;
    if(!night) return range;
    new bool:lit=FieldLight[p];
    new v=GetPlayerVehicleID(p);
    if(v>0 && v<MAX_VEHICLES && BlackoutHeadlamp[v]) {
        range*=1.12+0.09*float(BlackoutHeadlamp[v]);
    } else {
        for(new c;c<3;c++) if(BlackoutCircuit(c,GRID_PERIMETER)) {
            new Float:dx=x-(CampPos[c][0]+CampHalfSize[c][0]-7.0),Float:dy=y-(CampPos[c][1]+6.0);
            if(dx*dx+dy*dy<625.0 && floatabs(z-CampPos[c][2])<6.0) lit=true;
        }
        if(lit) range*=1.33;
    }
    return range;
}
stock BlackoutShaderReset(p) {
    if(IsValidPlayerTextDraw(p,BlackoutAtmosphere[p])) PlayerTextDrawDestroy(p,BlackoutAtmosphere[p]);
    BlackoutAtmosphere[p]=PlayerText:INVALID_TEXT_DRAW;
    BlackoutAtmosphereCode[p]=-1;
}
stock BlackoutShaderState(p,region,weather,hour) {
    if(IsPlayerNPC(p)) return 0;
    new code=region*10000+weather*100+hour;
    if(BlackoutAtmosphereCode[p]==code) return 1;
    if(!IsValidPlayerTextDraw(p,BlackoutAtmosphere[p])) {
        BlackoutAtmosphere[p]=CreatePlayerTextDraw(p,2.0,2.0,"~n~");
        if(!IsValidPlayerTextDraw(p,BlackoutAtmosphere[p])) return 0;
        PlayerTextDrawFont(p,BlackoutAtmosphere[p],TEXT_DRAW_FONT_1);
        PlayerTextDrawColour(p,BlackoutAtmosphere[p],0x00000000);
        PlayerTextDrawSetOutline(p,BlackoutAtmosphere[p],0);
        PlayerTextDrawSetShadow(p,BlackoutAtmosphere[p],0);
    }
    new signal[16];format(signal,sizeof signal,"!ZSG!%05d",code);
    PlayerTextDrawSetString(p,BlackoutAtmosphere[p],signal);
    PlayerTextDrawShow(p,BlackoutAtmosphere[p]);
    BlackoutAtmosphereCode[p]=code;
    return 1;
}
