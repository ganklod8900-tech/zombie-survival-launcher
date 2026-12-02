#define REGION_PAGE 48
#define ROUTES_PAGE 49
#define INTEL_PAGE 50
#define SIGNALS_PAGE 51
#define QUICK_PAGE 52
#define TARGETS_PAGE 53
#define REGION_HELP_PAGE 54
#define FIELD_FLASH_SLOT 9
new bool:FieldWaypointActive[MAX_PLAYERS],Float:FieldWaypointPos[MAX_PLAYERS][3];
new FieldWaypointName[MAX_PLAYERS][88];
new FieldRoute[MAX_PLAYERS],FieldRouteStep[MAX_PLAYERS],FieldRegionSelected[MAX_PLAYERS],FieldLayer[MAX_PLAYERS];
new FieldIntelRefresh[MAX_PLAYERS],FieldSignalAfter[MAX_PLAYERS],bool:FieldLight[MAX_PLAYERS];
new FieldWeather[MAX_PLAYERS],FieldWeatherClimate[MAX_PLAYERS];

new const FieldRouteNames[][]={
    "Лос-Сантос · магистраль","Лос-Сантос · дворы",
    "Доки · южная дорога","Доки · прибрежный обход","Доки · лесной переход",
    "Вегас · западный проезд","Вегас · служебные проходы",
    "Пустыня · шоссе","Пустыня · обход постов",
    "Округа · дорога к лагерю","Округа · лесная тропа"
};
new const FieldRouteRegions[]={REGION_LS,REGION_LS,REGION_SF,REGION_SF,REGION_SF,REGION_LV,REGION_LV,REGION_DESERT,REGION_DESERT,REGION_RURAL,REGION_RURAL};
new const bool:FieldRouteFoot[]={false,true,false,false,true,false,true,false,true,false,true};
// Stable site ids. Each route uses its own ordered waypoints.
new const FieldRouteSites[][5]={
    {0,2,4,3,-1},{0,55,54,6,-1},
    {22,48,49,23,53},{22,50,51,17,53},{22,48,63,64,53},
    {39,57,34,58,-1},{39,60,35,59,-1},
    {60,61,30,47,-1},{60,28,62,31,-1},
    {44,14,17,53,-1},{44,63,64,65,53}
};
new bool:FieldPointValid[sizeof WorldLocation],Float:FieldPointPos[sizeof WorldLocation][3];
new bool:FieldRoadValid[sizeof WorldLocation],Float:FieldRoadZ[sizeof WorldLocation];
new Float:FieldWaypointRadius[MAX_PLAYERS];

stock bool:FieldWaypoint(p,Float:x,Float:y,Float:z,Float:radius,const name[]="Отмеченная точка") {
    if(!SetPlayerCheckpoint(p,x,y,z,radius)) return false;
    FieldRoute[p]=0;
    FieldWaypointActive[p]=true;
    FieldWaypointPos[p][0]=x;FieldWaypointPos[p][1]=y;FieldWaypointPos[p][2]=z;
    FieldWaypointRadius[p]=radius;
    format(FieldWaypointName[p],sizeof FieldWaypointName[],"%s",name);
    return true;
}
stock FieldWaypointClear(p) {
    DisablePlayerCheckpoint(p);
    FieldWaypointActive[p]=false;FieldRoute[p]=0;FieldRouteStep[p]=0;
}
stock FieldRouteLoad() {
    for(new s;s<sizeof WorldLocation;s++) {
        new Float:x=WorldLocation[s][0],Float:y=WorldLocation[s][1],Float:z;
        if(TerrainWalkable(x,y,z)) {FieldRoadValid[s]=true;FieldRoadZ[s]=z+0.9;}
        if(RoadCacheActive[s]) {
            FieldPointValid[s]=true;
            for(new axis;axis<3;axis++) FieldPointPos[s][axis]=RoadCachePos[s][axis];
        } else if(TerrainWalkable(x,y,z)) {
            FieldPointValid[s]=true;FieldPointPos[s][0]=x;FieldPointPos[s][1]=y;FieldPointPos[s][2]=z+0.9;
        }
    }
}
stock bool:FieldRoutePoint(p,route,step) {
    if(route<0 || route>=sizeof FieldRouteSites || step<0 || step>=sizeof FieldRouteSites[]) return false;
    while(step<sizeof FieldRouteSites[]) {
        new slot=FieldRouteSites[route][step];
        if(slot<0) break;
        if(FieldRouteFoot[route]?FieldPointValid[slot]:FieldRoadValid[slot]) {
            new label[88];if(!RegionSiteName(slot,label,sizeof label)) format(label,sizeof label,"%s",FieldRouteNames[route]);
            new bool:foot=FieldRouteFoot[route];
            if(!FieldWaypoint(p,foot?FieldPointPos[slot][0]:WorldLocation[slot][0],foot?FieldPointPos[slot][1]:WorldLocation[slot][1],
                foot?FieldPointPos[slot][2]:FieldRoadZ[slot],foot?10.0:18.0,label)) return false;
            FieldRoute[p]=route+1;FieldRouteStep[p]=step;
            return true;
        }
        step++;
    }
    return false;
}
stock FieldAdvance(p) {
    if(!FieldWaypointActive[p] || !Auth[p] || DownUntil[p] || World[p]!=0 || Inside[p]!=0 ||
        !IsPlayerInRangeOfPoint(p,FieldWaypointRadius[p]+1.0,FieldWaypointPos[p][0],FieldWaypointPos[p][1],FieldWaypointPos[p][2])) return 0;
    if(FieldRoute[p]) {
        new route=FieldRoute[p]-1;
        if(FieldRouteFoot[route] && (GetPlayerState(p)==PLAYER_STATE_DRIVER || GetPlayerState(p)==PLAYER_STATE_PASSENGER)) {
            HudNotice(p,"Этот участок нужно пройти пешком.");
            return 1;
        }
        if(FieldRoutePoint(p,route,FieldRouteStep[p]+1)) {HudNotice(p,"Следующий участок отмечен.");return 1;}
    }
    FieldWaypointClear(p);
    HudNotice(p,"Ты у отмеченной точки.");
    return 1;
}
stock FieldRouteCheck(p) {
    if(FieldRoute[p] && GetPlayerState(p)==PLAYER_STATE_ONFOOT && IsPlayerInCheckpoint(p)) return FieldAdvance(p);
    return 0;
}
stock FieldWorldReset(p) {
    FieldWaypointClear(p);
    FieldRegionSelected[p]=0;FieldLayer[p]=0;FieldIntelRefresh[p]=0;FieldSignalAfter[p]=0;
    FieldLight[p]=false;FieldWeather[p]=0;
}
stock FieldLocalWeather(p) {
    new weather=ClimateWeather[ClimateStep],region=4;
    if(World[p]==0 && Inside[p]==0) {
        region=RegionAt(PX[p],PY[p]);
        weather=BlackoutWeather(region,ClimateStep);
    }
    if(FieldWeather[p]!=weather+1 || FieldWeatherClimate[p]!=ClimateStep) {
        FieldWeather[p]=weather+1;FieldWeatherClimate[p]=ClimateStep;
        SetPlayerWeather(p,weather);
    }
    new hour,minute;GetPlayerTime(p,hour,minute);
    BlackoutShaderState(p,region,weather,hour);
    return 1;
}
stock FieldObserve(p) {
    if(World[p]!=0 || Inside[p]!=0 || FieldIntelRefresh[p]>gettime()) return 0;
    FieldIntelRefresh[p]=gettime()+12;
    new bool:used[sizeof WorldLocation],site=RoadCacheNearest(PX[p],PY[p],used,47.0);
    if(site<0) return 0;
    new stable,Float:closest=48.0*48.0;
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v] && !VDead[v] && !VOwner[v] && IsValidVehicle(v) && GetVehicleVirtualWorld(v)==0) {
        new Float:x,Float:y,Float:z;GetVehiclePos(v,x,y,z);
        new Float:dx=PX[p]-x,Float:dy=PY[p]-y,Float:distance=dx*dx+dy*dy;
        if(distance<closest && floatabs(PZ[p]-z)<8.0 && RoadCarAvailable(v)) {
            stable=VehicleID[v];closest=distance;
        }
    }
    if(!FieldDiscover(p,site)) return 0;
    new q[750],now=gettime();
    format(q,sizeof q,"INSERT INTO field_observations VALUES(%d,%d,%d,%d,%d) ON CONFLICT(account,site) DO UPDATE SET seen=excluded.seen,car=CASE WHEN excluded.car>0 THEN excluded.car ELSE field_observations.car END,car_seen=CASE WHEN excluded.car>0 THEN excluded.car_seen ELSE field_observations.car_seen END WHERE field_observations.seen<=%d OR (excluded.car>0 AND field_observations.car<>excluded.car);",Account[p],site,now,stable,stable?now:0,now-180);
    return SQL(q);
}
stock FieldSaveSignal(p,kind) {
    if(kind<0 || kind>3 || World[p]!=0 || Inside[p]!=0 || !Auth[p] || !Spawned[p] ||
        FieldSignalAfter[p]>gettime()) return 0;
    new Float:x,Float:y,Float:z;GetPlayerPos(p,x,y,z);
    new q[390];
    format(q,sizeof q,"INSERT INTO field_signals VALUES(%d,%d,%.4f,%.4f,%.4f,%d) ON CONFLICT(account,kind) DO UPDATE SET x=excluded.x,y=excluded.y,z=excluded.z,placed=excluded.placed;",Account[p],kind,x,y,z,gettime());
    if(!SQL(q)) return 0;
    FieldSignalAfter[p]=gettime()+8;
    return 1;
}
stock bool:FieldSelectSignal(p,account,kind,placed) {
    new q[240];
    format(q,sizeof q,"SELECT x,y,z FROM field_signals WHERE account=%d AND kind=%d AND placed=%d AND placed>%d;",account,kind,placed,gettime()-720);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || !DB_GetRowCount(r)) {if(r) DB_FreeResultSet(r);return false;}
    new bool:ok=FieldWaypoint(p,DB_GetFieldFloat(r,0),DB_GetFieldFloat(r,1),DB_GetFieldFloat(r,2),5.0,"Метка отряда");
    DB_FreeResultSet(r);return ok;
}
stock bool:FieldToggleLight(p) {
    if(FieldLight[p]) {
        if(IsPlayerAttachedObjectSlotUsed(p,FIELD_FLASH_SLOT)) RemovePlayerAttachedObject(p,FIELD_FLASH_SLOT);
        FieldLight[p]=false;return true;
    }
    if(IsPlayerAttachedObjectSlotUsed(p,FIELD_FLASH_SLOT)) return false;
    FieldLight[p]=SetPlayerAttachedObject(p,FIELD_FLASH_SLOT,18641,6,0.07,0.03,0.0,0.0,90.0,0.0);
    return FieldLight[p];
}
stock bool:FieldQuickUse(p,slot) {
    if(!Healthy || !Auth[p] || !Spawned[p] || DownUntil[p] || WVehicle[p]) return false;
    switch(slot) {
        case 1:return Consume(p,10);
        case 2:return Consume(p,1);
        case 3:return FieldToggleLight(p);
    }
    return false;
}

stock FieldHudLine(p,slot,const rich[],const plain[],colour) {
    if((RichInterface[p] && rich[0]) || (!RichInterface[p] && plain[0])) {
        if(RichInterface[p]) HudSetText(p,SurvivalHUD[p][slot],rich);
        else PlayerTextDrawSetString(p,SurvivalHUD[p][slot],plain);
        PlayerTextDrawColour(p,SurvivalHUD[p][slot],colour);
        PlayerTextDrawShow(p,SurvivalHUD[p][slot]);
    } else PlayerTextDrawHide(p,SurvivalHUD[p][slot]);
}
stock FieldHudUpdate(p) {
    new rich[192],plain[48],now=gettime();
    if(FieldWaypointActive[p] && World[p]==0 && Inside[p]==0) {
        new Float:x,Float:y,Float:z;GetPlayerPos(p,x,y,z);
        new Float:dx=x-FieldWaypointPos[p][0],Float:dy=y-FieldWaypointPos[p][1];
        new distance=floatround(floatsqroot(dx*dx+dy*dy));
        format(rich,sizeof rich,"%s · %d м",FieldWaypointName[p],distance);
        format(plain,sizeof plain,"%d m",distance);
    }
    FieldHudLine(p,18,rich,plain,0x9DDAF8FF);
    rich[0]=0;plain[0]=0;
    new v=GetPlayerVehicleID(p);
    if(v>0 && v<MAX_VEHICLES && VehicleID[v] && !VDead[v]) {
        format(rich,sizeof rich,"Топливо %d%% · мотор %d%% · заряд %d%% · %d км",HudPercent(VFuel[v]),HudPercent(VEngine[v]),HudPercent(VBattery[v]),FieldRangeKm(v,VFieldBuild[v]));
        format(plain,sizeof plain,"%d%% / %d%% / %d%%   %d km",HudPercent(VFuel[v]),HudPercent(VEngine[v]),HudPercent(VBattery[v]),FieldRangeKm(v,VFieldBuild[v]));
    }
    FieldHudLine(p,19,rich,plain,0xE7B870FF);
    rich[0]=0;plain[0]=0;
    if(v>0 && v<MAX_VEHICLES && NightTrunkSpace(v)) format(rich,sizeof rich,"Ящик конвоя в багажнике");
    else if(v>0 && v<MAX_VEHICLES && BlackoutCargoSpace(v)) format(rich,sizeof rich,"Генератор в багажнике · Энджел-Пайн");
    else if(NightPhase==NIGHT_HAND && NightCarrier==Account[p]) format(rich,sizeof rich,"Ты несёшь груз конвоя");
    else if(v>0 && v<MAX_VEHICLES && VehicleID[v] && !VDead[v]) {
        if(VFuel[v]<1.0) format(rich,sizeof rich,"Нет топлива");
        else if(VBattery[v]<1.0) format(rich,sizeof rich,"Разряжен аккумулятор");
        else if(VEngine[v]<1.0) format(rich,sizeof rich,"Двигатель сломан");
        else if(VTyres[v]<25.0) format(rich,sizeof rich,"Шины изношены · нужна запаска");
    }
    if(rich[0]) format(plain,sizeof plain,"+");
    FieldHudLine(p,20,rich,plain,0xB5E6ACFF);
    rich[0]=0;plain[0]=0;
    new condition;
    if(DownUntil[p]>now) {
        condition=3;format(rich,sizeof rich,"До потери сознания %d сек",DownUntil[p]-now);
        format(plain,sizeof plain,"%d",DownUntil[p]-now);
    } else if(Bleeding[p]) condition=1;
    else if(Fracture[p]) condition=2;
    if(!RichInterface[p] && condition && condition!=HudCondition[p] && !IsPlayerNPC(p)) {
        switch(condition) {
            case 1:RussianChat(p,BAD,"Кровотечение. Примени бинт через быстрые действия.");
            case 2:RussianChat(p,BAD,"Перелом. В рюкзаке можно применить шину.");
        }
    }
    HudCondition[p]=condition;
    if(!condition && RichInterface[p]) {
        for(new peer;peer<MAX_PLAYERS;peer++) if(peer!=p && Auth[peer] && Spawned[peer] && DownUntil[peer]>now &&
            World[p]==World[peer] && Inside[p]==Inside[peer]) {
            new name[MAX_PLAYER_NAME];GetPlayerName(peer,name,sizeof name);
            new Float:d=GetPlayerDistanceFromPoint(p,PX[peer],PY[peer],PZ[peer]);
            format(rich,sizeof rich,"%s ранен · %.0f м",name,d);
            break;
        }
    }
    FieldHudLine(p,21,rich,plain,0xFF8D83FF);
    return 1;
}

// The same situation survives reboot within the current thirty-minute window.
new const FieldIncidentSites[][4]={{2,4,54,56},{22,48,49,50},{34,35,57,59},{30,47,60,61},{14,17,63,65}};
stock FieldIncidentCycle() {return gettime()/1800;}
stock FieldIncidentKind(region) {return (FieldIncidentCycle()+region)%3;}
stock FieldIncidentSite(region) {
    new start=(FieldIncidentCycle()+region)%sizeof FieldIncidentSites[];
    for(new i;i<sizeof FieldIncidentSites[];i++) {
        new s=FieldIncidentSites[region][(start+i)%sizeof FieldIncidentSites[]];
        if(RoadCacheActive[s]) return s;
    }
    return -1;
}
stock bool:FieldIncidentNear(Float:x,Float:y,Float:z) {
    new r=RegionAt(x,y),s=FieldIncidentSite(r);
    if(s<0 || FieldIncidentKind(r)!=1) return false;
    new Float:dx=x-RoadCachePos[s][0],Float:dy=y-RoadCachePos[s][1];
    return dx*dx+dy*dy<145.0*145.0 && floatabs(z-RoadCachePos[s][2])<14.0;
}
stock FieldIncidentBonus(p,site,item) {
    if(BagSize(p)>=20) return 0;
    for(new r;r<FIELD_REGIONS;r++) if(FieldIncidentKind(r)!=1 && FieldIncidentSite(r)==site) {
        new q[330];
        format(q,sizeof q,"INSERT INTO field_incident_claim VALUES(%d,%d) ON CONFLICT(region) DO UPDATE SET cycle=excluded.cycle WHERE field_incident_claim.cycle<excluded.cycle;",r,FieldIncidentCycle());
        if(!SQL(q)) return -1;
        if(Scalar("SELECT changes();")!=1) continue;
        if(!Grant(p,FieldIncidentKind(r)==2?4:item,1)) return -1;
        return 1;
    }
    return 0;
}
