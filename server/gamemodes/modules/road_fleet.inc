#define ROAD_FLEET_LIMIT 168
#define ROAD_CARS_PER_LOCATION 2
new RoadFleetNext;
new RoadSceneryCount,Float:RoadScenerySlot[sizeof WorldLocation*ROAD_CARS_PER_LOCATION][3];
stock RoadSpawnPoint(slot,&Float:x,&Float:y,&Float:z,&Float:angle) {
    new location=slot/ROAD_CARS_PER_LOCATION;
    if(location<0 || location>=sizeof WorldLocation) return 0;
    angle=WorldLocation[location][2];
    new Float:ox=WorldLocation[location][0],Float:oy=WorldLocation[location][1],Float:base;
    if(!TerrainHeight(ox,oy,base)) return 0;
    new side=slot%ROAD_CARS_PER_LOCATION ? 1:-1;
    for(new i;i<12;i++) {
        new Float:along=float(side)*(8.0+float(i%4)*6.0), Float:across=float(side)*(5.0+float(i/4)*6.0);
        x=ox+floatsin(angle,degrees)*along+floatcos(angle,degrees)*across;
        y=oy+floatcos(angle,degrees)*along-floatsin(angle,degrees)*across;
        if(!TerrainWalkable(x,y,z) || floatabs(z-base)>6.0 || CampPerimeter(x,y,66.0)>=0) continue;
        new Float:corner;
        if(!TerrainHeight(x+2.0,y-2.0,corner) || floatabs(corner-z)>0.85) continue;
        if(!TerrainHeight(x-2.0,y+2.0,corner) || floatabs(corner-z)>0.85) continue;
        z+=0.8;
        if(side<0) angle+=180.0;
        return 1;
    }
    return 0;
}
stock bool:RoadPlant(slot,bool:force=false) {
    new Float:x,Float:y,Float:z,Float:angle;
    if(!RoadSpawnPoint(slot,x,y,z,angle)) return false;
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v] && !VDead[v]) {
        new Float:vx,Float:vy,Float:vz;GetVehiclePos(v,vx,vy,vz);
        if((vx-x)*(vx-x)+(vy-y)*(vy-y)+(vz-z)*(vz-z)<25.0) return false;
    }
    if(!force) for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Spawned[p] && GetPlayerVirtualWorld(p)==0 && IsPlayerInRangeOfPoint(p,180.0,x,y,z)) return false;
    new model=RegionCarModel(slot/ROAD_CARS_PER_LOCATION,slot),v=CreateVehicle(model,x,y,z,angle,-1,-1,-1);
    if(v==INVALID_VEHICLE_ID) return false;
    new q[420],stable,bool:ok=SQL("BEGIN IMMEDIATE;"),bool:flat;
    if(ok) {
        new location=slot/ROAD_CARS_PER_LOCATION,bool:starter=(location==0 || location==16 || location==39),
            bool:donor=!starter && slot%11==4;
        flat=!starter && slot%9==5;
        format(q,sizeof q,"INSERT INTO vehicles(model,x,y,z,angle,locked,fuel,health,engine,battery,tyres) VALUES(%d,%.3f,%.3f,%.3f,%.3f,%d,%d,%d,%d,%d,%d);",
            model,x,y,z,angle,_:(!starter && !donor && slot%5!=0),(!starter && slot%9==1)?0:24+slot%39,
            donor?495:720+slot%201,donor?0:55+slot%43,(!starter && slot%9==3)?0:30+slot%61,flat?14:55+slot%41);
        ok=SQL(q);
    }
    if(ok) {
        stable=Scalar("SELECT last_insert_rowid();");
        format(q,sizeof q,"UPDATE road_vehicle_slots SET vehicle_id=%d,ready=0 WHERE id=%d AND vehicle_id IS NULL;",stable,slot);
        ok=SQL(q) && Scalar("SELECT changes();")==1;
    }
    if(ok && flat) {
        format(q,sizeof q,"INSERT INTO vehicle_fieldwork(vehicle_id,tyre_mask) VALUES(%d,1);",stable);
        ok=SQL(q);
    }
    if(ok) ok=SQL("COMMIT;");
    if(!ok) {Rollback();DestroyVehicle(v);return false;}
    format(q,sizeof q,"SELECT v.*,0 AS parked,0 AS odometer FROM vehicles v WHERE id=%d;",stable);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || !DB_GetRowCount(r)) {
        if(r) DB_FreeResultSet(r);
        DestroyVehicle(v);
        FailClosed("Road fleet load");
        return false;
    }
    new bool:locked=DB_GetFieldIntByName(r,"locked")!=0;
    new okLoad=LoadSpawnedCar(v,r);
    DB_FreeResultSet(r);
    VLocked[v]=locked;
    SetVehicleParamsEx(v,0,0,0,locked,0,0,0);
    return okLoad!=0;
}
stock bool:RoadFleet(bool:force=false) {
    if(!force && RoadFleetNext>gettime()) return true;
    RoadFleetNext=gettime()+45;
    new now=gettime(),q[410],count;
    if(force) RoadSceneryCount=0;
    if(force) for(new i;i<sizeof WorldLocation*ROAD_CARS_PER_LOCATION;i++) {
        new Float:x,Float:y,Float:z,Float:a;
        if(!RoadSpawnPoint(i,x,y,z,a)) continue;
        RoadScenerySlot[RoadSceneryCount][0]=x;
        RoadScenerySlot[RoadSceneryCount][1]=y;
        RoadScenerySlot[RoadSceneryCount++][2]=z;
        format(q,sizeof q,"INSERT OR IGNORE INTO road_vehicle_slots(id) VALUES(%d);",i);
        if(!SQL(q)) return false;
    }
    format(q,sizeof q,"UPDATE road_vehicle_slots SET vehicle_id=NULL,ready=%d WHERE vehicle_id IN(SELECT id FROM vehicles WHERE destroyed=1 OR owner_id IS NOT NULL);",now+600);
    if(!SQL(q)) return false;
    format(q,sizeof q,"SELECT id FROM road_vehicle_slots WHERE vehicle_id IS NULL AND ready<=%d ORDER BY id;",now);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r) return false;
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v] && !VDead[v]) count++;
    new slots[sizeof WorldLocation*ROAD_CARS_PER_LOCATION],n;
    for(new i,m=DB_GetRowCount(r);i<m && n<sizeof slots;i++) {slots[n++]=DB_GetFieldInt(r,0);DB_SelectNextRow(r);}
    DB_FreeResultSet(r);
    for(new i;i<n && count<ROAD_FLEET_LIMIT && Healthy;i++) if(RoadPlant(slots[i],force)) count++;
    return Healthy;
}

stock bool:RoadSceneryClear(Float:x,Float:y,Float:z,Float:radius) {
    for(new i;i<RoadSceneryCount;i++) if(floatabs(z-RoadScenerySlot[i][2])<3.5) {
        new Float:dx=x-RoadScenerySlot[i][0],Float:dy=y-RoadScenerySlot[i][1];
        if(dx*dx+dy*dy<radius*radius) return false;
    }
    return true;
}

stock bool:RoadCarAvailable(v) {
    if(!VehicleID[v] || VDead[v] || VOwner[v] || VFleetCamp[v] || !IsValidVehicle(v) || GetVehicleVirtualWorld(v)!=0 ||
       VehicleInWorkshop(v) || !CarStopped(v)) return false;
    new Float:health;GetVehicleHealth(v,health);
    if(health<=251.0) return false;
    for(new p;p<MAX_PLAYERS;p++) if(IsPlayerConnected(p) && GetPlayerVehicleID(p)==v) return false;
    return true;
}
stock MarkNearestRoadCar(p) {
    if(GetPlayerVirtualWorld(p)!=0 || GetPlayerInterior(p)!=0) return 0;
    new Float:x,Float:y,Float:z;
    GetPlayerPos(p,x,y,z);
    new chosen=INVALID_VEHICLE_ID,Float:best=100000000.0;
    for(new v=1;v<MAX_VEHICLES;v++) if(RoadCarAvailable(v)) {
        new Float:vx,Float:vy,Float:vz;GetVehiclePos(v,vx,vy,vz);
        new camp=CampBoundaryXY(vx,vy);
        if(camp>=0 && camp!=CampBoundaryXY(x,y)) continue;
        new Float:dx=vx-x,Float:dy=vy-y,Float:distance=dx*dx+dy*dy;
        if(VFuel[v]<1.0 || VBattery[v]<1.0 || VEngine[v]<1.0) distance+=170.0*170.0;
        if(distance<best) {best=distance;chosen=v;}
    }
    if(chosen==INVALID_VEHICLE_ID) {HudNotice(p,"Сейчас не видно брошенных машин.");return 0;}
    GetVehiclePos(chosen,x,y,z);
    FieldWaypoint(p,x,y,z,6.0,"Брошенная машина");
    new text[180],Float:distance=GetPlayerDistanceFromPoint(p,x,y,z);
    format(text,sizeof text,"Машина: %.0f м · %s · топливо %.0f%%.",distance,VLocked[chosen] ? "нужна отмычка":"дверь открыта",VFuel[chosen]);
    HudNotice(p,text);
    return 1;
}
