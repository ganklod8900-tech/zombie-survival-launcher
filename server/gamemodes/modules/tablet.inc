// The map is a tactical plot on the native 640 x 448 textdraw canvas.
#define TABLET_MAP_PAGE 41
#define TABLET_PREF_PAGE 42
#define TABLET_ROAD_PAGE 43
#define TABLET_MAP_FIRST 58
#define TABLET_MARKERS 36
new TabletMarkerCount[MAX_PLAYERS], TabletMarkerAction[MAX_PLAYERS][TABLET_MARKERS][32];

stock TabletNearestCamp(p) {
    new best;
    new Float:x, Float:y, Float:z, Float:nearest=100000000.0;
    GetPlayerPos(p,x,y,z);
    for(new c;c<CAMP_COUNT;c++) {
        new Float:dx=x-CampPos[c][0], Float:dy=y-CampPos[c][1], Float:distance=dx*dx+dy*dy;
        if(distance<nearest && LWDefense[c]>0) {
            nearest=distance;
            best=c;
        }
    }
    return best;
}

stock TabletObjective(p,caption[],size) {
    switch(LWStoryPhase) {
        case 0:format(caption,size,"Нужны 2 еды и 2 воды в лагере");
        case 1: {
            new c=TabletNearestCamp(p);
            format(caption,size,"Дерево %d/10 · лом %d/8 · детали %d/4",LivingStock(c,5),LivingStock(c,6),LivingStock(c,7));
        }
        case 2:format(caption,size,"Обыщи четыре ящика в бункере");
        case 3:format(caption,size,"Укреплённые районы %d/2",Scalar("SELECT count(*) FROM districts WHERE powered=1 AND defense>=50;"));
        case 4: {
            new step=Scalar("SELECT route FROM lws_convoy WHERE id=1;");
            format(caption,size,"Точки маршрута конвоя %d/3",step);
        }
        case 5:format(caption,size,"Топливо %d/6 · детали %d/6 · аптечки %d/4",EvacFuel,EvacParts,EvacMedkits);
        default:format(caption,size,"Продолжай изучать мир");
    }
}

stock TabletRoute(p) {
    new Float:x,Float:y,Float:z;
    switch(LWStoryPhase) {
        case 0,1: {
            new camp=TabletNearestCamp(p);
            if(PlayerCamp(p)!=camp) {
                TerminalClose(p);
                if(!MarkCampEntrance(p,camp)) return 0;
                return HudNotice(p,"Маршрут к цели отмечен");
            }
            x=CampPos[camp][0];y=CampPos[camp][1];z=CampPos[camp][2];
        }
        case 2: {x=LWRaidEntry[3][0];y=LWRaidEntry[3][1];z=LWRaidEntry[3][2];}
        case 3: {
            new candidate=-1;
            for(new district;district<sizeof DistrictPos;district++) {
                if(DistrictPower[district] && DistrictDefense[district]>=50) continue;
                candidate=district;
                break;
            }
            if(candidate<0) return HudNotice(p,"Районы захвачены. Журнал обновляется");
            x=DistrictPos[candidate][0];y=DistrictPos[candidate][1];z=DistrictPos[candidate][2];
        }
        case 4: {
            new step=Scalar("SELECT route FROM lws_convoy WHERE id=1;");
            if(IsValidVehicle(LWConvoyVehicle) && step>=0 && step<sizeof LWConvoyRoute) {
                x=LWConvoyRoute[step][0];y=LWConvoyRoute[step][1];z=LWConvoyRoute[step][2];
            } else {x=1370.0;y=-1640.0;z=13.5;}
        }
        case 5: {x=EvacPos[0];y=EvacPos[1];z=EvacPos[2];}
        default:return HudNotice(p,"Кампания завершена");
    }
    TerminalClose(p);
    FieldWaypoint(p,x,y,z,5.0);
    HudNotice(p,"Маршрут к цели отмечен");
    return 1;
}

stock TabletPin(p,Float:x,Float:y,colour,const action[]) {
    new index=TabletMarkerCount[p];
    if(index>=TABLET_MARKERS || x < -3000.0 || x > 3000.0 || y < -3000.0 || y > 3000.0) return 0;
    new Float:plotX=61.0+(x+3000.0)*0.040,Float:plotY=134.0+(3000.0-y)*0.032;
    new slot=TABLET_MAP_FIRST+index;
    new Float:half=action[0]?3.0:(colour==0xF3F4F5FF?2.0:1.35);
    TerminalDraw[p][slot]=HudSprite(p,plotX-half,plotY-half,half*2.0,half*2.0,colour);
    format(TabletMarkerAction[p][index],32,"%s",action);
    if(action[0]) PlayerTextDrawSetSelectable(p,TerminalDraw[p][slot],true);
    TabletMarkerCount[p]++;
    return 1;
}

stock TabletMap(p) {
    TerminalHeader(p,"Тактическая карта · выбери метку");
    if(!RichInterface[p]) {
        TerminalCard(p,0,"Отметить цель","Маршрут к текущей цели кампании","track:objective");
        TerminalCard(p,1,"Экспедиции","Точки с припасами","page:5");
        TerminalCard(p,2,"Лагеря","Выбери безопасное место","page:16");
        TerminalCard(p,3,"Мои машины","Найти машину через гараж","page:4");
        TerminalCard(p,4,"Орды","Последние позиции и предупреждения","lwpage:38");
        TerminalCard(p,5,"Вылазки","Выбери здание и поставь метку","lwpage:31");
        TerminalCard(p,6,"Найти транспорт","Отметить ближайшую брошенную машину","road:near");
        TerminalCard(p,7,"Придорожные точки","Ближайшие завалы и тайники","page:43");
        TerminalCard(p,8,"Регионы и маршруты","Проезды, обходы и разведка","page:48");
        TerminalCard(p,9,"Штат после отключения","Новые зоны и электросеть","page:72");
        TerminalCard(p,10,"Улицы Гроув","Отметить квартал за южными воротами","street:grove");
        TerminalCard(p,11,"Ориентиры районов","Пять уличных маршрутов","page:79");
        return 1;
    }
    TerminalDraw[p][56]=HudSprite(p,53.0,122.0,258.0,218.0,0x16232EFF);
    TerminalDraw[p][57]=HudLabel(p,60.0,324.0,"Лагеря · вылазки · орды · машины",0.16);
    // Grid, reference labels and the north arrow are independent of the pins.
    for(new i;i<3;i++) {
        TerminalDraw[p][94+i]=HudSprite(p,121.0+float(i)*60.0,134.0,0.8,192.0,0x35454FFF);
        TerminalDraw[p][97+i]=HudSprite(p,61.0,182.0+float(i)*48.0,240.0,0.8,0x35454FFF);
    }
    TerminalDraw[p][100]=HudLabel(p,274.0,153.0,"ЛВ",0.19);
    TerminalDraw[p][101]=HudLabel(p,74.0,206.0,"СФ",0.19);
    TerminalDraw[p][102]=HudLabel(p,257.0,276.0,"ЛС",0.19);
    TerminalDraw[p][103]=HudLabel(p,61.0,123.0,"С",0.17);
    new action[32];
    for(new c;c<CAMP_COUNT;c++){
        format(action,sizeof action,"camp:%d",c);
        TabletPin(p,CampPos[c][0],CampPos[c][1],0xA5D9A0FF,action);
    }
    for(new site;site<4;site++){
        format(action,sizeof action,"lwraid:%d",site);
        TabletPin(p,LWRaidEntry[site][0],LWRaidEntry[site][1],0xEAC274FF,action);
    }
    for(new h;h<3;h++){
        if(LWHordeState[h]==0 || LWHordeState[h]==1) {
            new next=(LWHordeNode[h]+1)%3,camp=LWHordeTarget[h];
            new Float:targetX=LWHordeState[h]==0?LWHordeNodes[h][next][0]:CampPos[camp][0]-90.0;
            new Float:targetY=LWHordeState[h]==0?LWHordeNodes[h][next][1]:CampPos[camp][1];
            new Float:x=LWHordePos[h][0],Float:y=LWHordePos[h][1];
            TabletPin(p,x+(targetX-x)*0.44,y+(targetY-y)*0.44,0x9A574EFF,"");
            TabletPin(p,x+(targetX-x)*0.9,y+(targetY-y)*0.9,0x673D3AFF,"");
        }
        format(action,sizeof action,"horde-map:%d",h);
        TabletPin(p,LWHordePos[h][0],LWHordePos[h][1],0xEB876FFF,action);
    }
    for(new i;i<LWEditCount;i++) if(LWEditKind[i]==2) {
        format(action,sizeof action,"refuge:%d",LWEditID[i]);
        TabletPin(p,LWEditPos[i][0],LWEditPos[i][1],0xA5D9A0FF,action);
    }
    new q[256];
    format(q,sizeof q,"SELECT vehicles.id,vehicles.x,vehicles.y FROM vehicles LEFT JOIN vehicle_garage ON vehicle_garage.vehicle_id=vehicles.id WHERE owner_id=%d AND destroyed=0 AND COALESCE(parked,0)=0 ORDER BY id LIMIT 10;",Account[p]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(r) {
        for(new i,n=DB_GetRowCount(r);i<n;i++) {
            new stable=DB_GetFieldInt(r,0),Float:x=DB_GetFieldFloat(r,1),Float:y=DB_GetFieldFloat(r,2),Float:z;
            for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v]==stable && IsValidVehicle(v)) {
                GetVehiclePos(v,x,y,z);
                break;
            }
            format(action,sizeof action,"car-map:%d",stable);
            TabletPin(p,x,y,0x7BC6EEFF,action);
            DB_SelectNextRow(r);
        }
        DB_FreeResultSet(r);
    }
    if(GetPlayerVirtualWorld(p)==0 && GetPlayerInterior(p)==0) {
        new Float:x,Float:y,Float:z;
        GetPlayerPos(p,x,y,z);
        TabletPin(p,x,y,0xF3F4F5FF,"");
    }
    TerminalCard(p,0,"Маршрут кампании","Отметить текущую цель","track:objective");
    TerminalCard(p,1,"Экспедиции","Места с припасами","page:5");
    TerminalCard(p,2,"Лагеря","Выбрать безопасную точку","page:16");
    TerminalCard(p,3,"Мои машины","Гараж, карта и восстановление","page:4");
    TerminalCard(p,4,"Активность орд","Группы и предупреждения","lwpage:38");
    TerminalCard(p,5,"Вылазки","Выбрать здание","lwpage:31");
    TerminalCard(p,6,"Штат после отключения","Новые зоны и электросеть","page:72");
    TerminalCard(p,7,"Улицы Гроув","Квартал за южными воротами","street:grove");
    TerminalCard(p,8,"Ориентиры районов","Пять уличных маршрутов","page:79");
    return 1;
}

stock TabletRoadCacheList(p) {
    TerminalHeader(p,"Придорожные точки");
    new bool:used[sizeof WorldLocation],Float:x,Float:y,Float:z;
    GetPlayerPos(p,x,y,z);
    for(new row;row<10;row++) {
        new slot=RoadCacheNearest(x,y,used,8500.0);
        if(slot<0) break;
        used[slot]=true;
        new text[140],details[125],action[24],region[55];
        new Float:dx=RoadCachePos[slot][0]-x,Float:dy=RoadCachePos[slot][1]-y;
        new bool:known=RoadCacheKnown(p,slot);
        RoadRegion(slot,region,sizeof region);
        if(!known || !RegionSiteName(slot,text,sizeof text))
            format(text,sizeof text,"%s №%02d",known?RoadCacheNames[floatround(WorldLocation[slot][3])]:"Необследованная точка",slot+1);
        format(details,sizeof details,"%s · %.0f м · %s",region,floatsqroot(dx*dx+dy*dy),known?"на разведкарте":"ориентир");
        format(action,sizeof action,"road:cache:%d",slot);
        TerminalCard(p,row,text,details,action);
    }
}
stock bool:TabletAction(p,const action[]) {
    if(!strfind(action,"arch:")) {
        new region=strval(action[5]);
        TerminalClose(p);
        if(MarkArchitectureLeg(p,region,0)) HudNotice(p,"Первый участок маршрута отмечен.");
        return true;
    }
    if(!strcmp(action,"street:grove")) {
        TerminalShow(p,GROVE_SCENE_PAGE);
        return true;
    }
    if(!strfind(action,"street:grove:")) {
        new stop=strval(action[13]),Float:z;
        TerminalClose(p);
        if(stop>=0 && stop<sizeof GroveStops && StreetSceneGround(GroveStops[stop],z) &&
           FieldWaypoint(p,StreetScene[GroveStops[stop]][StreetX],StreetScene[GroveStops[stop]][StreetY],
                z+0.9,4.0,GroveStopNames[stop])) HudNotice(p,GroveStopDirections[stop]);
        return true;
    }
    if(!strcmp(action,"interface-preview")) {
        TerminalClose(p);
        if(HudProbeBegin(p)) HudNotice(p,"Проверяю графический клиент. HUD включится автоматически.");
        return true;
    }
    if(!strfind(action,"hud-position:")) {
        TerminalClose(p);
        if(HudSetPosition(p,strval(action[13]))) HudNotice(p,"Положение индикаторов сохранено.");
        return true;
    }
    if(!strfind(action,"road:cache:")) {
        new slot=strval(action[11]);
        if(slot>=0 && slot<sizeof WorldLocation && RoadCacheActive[slot] && GetPlayerVirtualWorld(p)==0) {
            TerminalClose(p);
            new title[105];
            if(!RoadCacheKnown(p,slot) || !RegionSiteName(slot,title,sizeof title)) format(title,sizeof title,"Придорожная точка №%02d",slot+1);
            FieldWaypoint(p,RoadCachePos[slot][0],RoadCachePos[slot][1],RoadCachePos[slot][2],5.0,title);
            HudNotice(p,"Придорожная точка отмечена.");
        }
        return true;
    }
    if(!strcmp(action,"track:objective")) {
        TabletRoute(p);
        return true;
    }
    if(!strfind(action,"horde-map:")) {
        new h=strval(action[10]);
        if(h>=0 && h<3) {
            TerminalClose(p);
            FieldWaypoint(p,LWHordePos[h][0],LWHordePos[h][1],LWHordePos[h][2],10.0);
            HudNotice(p,"Последняя позиция орды отмечена");
        }
        return true;
    }
    if(!strfind(action,"car-map:")) {
        new stable=strval(action[8]),q[240];
        format(q,sizeof q,"SELECT count(*) FROM vehicles WHERE id=%d AND owner_id=%d AND destroyed=0;",stable,Account[p]);
        if(Scalar(q)==1) {
            for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v]==stable && IsValidVehicle(v) && !VDead[v]) {
                new Float:x,Float:y,Float:z;
                GetVehiclePos(v,x,y,z);
                TerminalClose(p);
                FieldWaypoint(p,x,y,z,7.0);
                HudNotice(p,"Твоя машина отмечена на радаре");
                return true;
            }
        }
        HudNotice(p,"Машина недоступна. Проверь гараж");
        TerminalClose(p);
        return true;
    }
    if(!strfind(action,"refuge:")) {
        new stable=strval(action[7]);
        for(new i;i<LWEditCount;i++) if(LWEditID[i]==stable && LWEditKind[i]==2) {
            TerminalClose(p);
            FieldWaypoint(p,LWEditPos[i][0],LWEditPos[i][1],LWEditPos[i][2]+0.9,5.0);
            HudNotice(p,"Убежище отмечено");
            break;
        }
        return true;
    }
    if(!strcmp(action,"interface-list")) {
        SetInterfaceMode(p,false);
        TerminalShow(p,TABLET_PREF_PAGE);
        return true;
    }
    if(!strfind(action,"hud-pref:")) {
        HudSetPreference(p,strval(action[9]));
        TerminalShow(p,TABLET_PREF_PAGE);
        return true;
    }
    return false;
}
