new const CarRescueNames[][]={"Грузовик доков","Внедорожник блокпоста","Скорая у госпиталя"};
new const CarRescueSlots[]={22,31,6};
new const CarRescueModels[]={499,470,416};
new CarRescueID[3],CarRescueCooldown[3],CarRescueKey[3],CarRescueHolder[3];
new CarFleetID[CAMP_COUNT],CarFleetCaptain[CAMP_COUNT],CarFleetPublic[CAMP_COUNT];

stock bool:FieldLoadOperations() {
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT site,vehicle_id,cooldown,key_open,key_account FROM vehicle_expeditions;");
    if(!r) return false;
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        new s=DB_GetFieldInt(r,0);
        CarRescueID[s]=DB_GetFieldInt(r,1);CarRescueCooldown[s]=DB_GetFieldInt(r,2);CarRescueKey[s]=DB_GetFieldInt(r,3);CarRescueHolder[s]=DB_GetFieldInt(r,4);
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    r=DB_ExecuteQuery(Database,"SELECT camp,vehicle_id,manager,open FROM vehicle_fleets;");
    if(!r) return false;
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        new c=DB_GetFieldInt(r,0);
        CarFleetID[c]=DB_GetFieldInt(r,1);CarFleetCaptain[c]=DB_GetFieldInt(r,2);CarFleetPublic[c]=DB_GetFieldInt(r,3);
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    return true;
}
stock bool:FieldVehicleSpace(Float:x,Float:y,Float:z) {
    for(new v=1;v<MAX_VEHICLES;v++) if(IsValidVehicle(v)) {
        new Float:a,Float:b,Float:c;GetVehiclePos(v,a,b,c);
        if((a-x)*(a-x)+(b-y)*(b-y)+(c-z)*(c-z)<30.0) return false;
    }
    return true;
}
stock FieldCampParking(c,&Float:x,&Float:y,&Float:z) {
    for(new i;i<5;i++) {
        x=CampPos[c][0]+22.0+float(i%2)*7.0;y=CampPos[c][1]-4.0-float(i/2)*7.0;
        if(TerrainWalkable(x,y,z) && floatabs(z+0.9-CampPos[c][2])<7.0 && FieldVehicleSpace(x,y,z+0.9)) {
            z+=0.9;return 1;
        }
    }
    return 0;
}
stock bool:FieldStageVehicle(v,model,Float:x,Float:y,Float:z,Float:angle,bool:rescue,&stable) {
    new q[340];format(q,sizeof q,"INSERT INTO vehicles(model,x,y,z,angle,locked,fuel,health,engine,battery,tyres) VALUES(%d,%.5f,%.5f,%.5f,%.3f,1,%d,%d,%d,%d,%d);",model,x,y,z,angle,rescue?8:60,rescue?650:870,rescue?0:80,rescue?18:72,rescue?55:86);
    if(!SQL(q)) return false;
    stable=Scalar("SELECT last_insert_rowid();");
    return v!=INVALID_VEHICLE_ID && stable>0;
}
stock bool:FieldFinishVehicle(v,stable) {
    new q[132];format(q,sizeof q,"SELECT * FROM vehicles WHERE id=%d;",stable);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || !DB_GetRowCount(r)) {if(r) DB_FreeResultSet(r);DestroyVehicle(v);FailClosed("Vehicle operations spawn");return false;}
    new bool:ok=LoadSpawnedCar(v,r)!=0;
    DB_FreeResultSet(r);
    return ok && FieldLoadOperations();
}
stock bool:FieldFleetCreate(p,c,bool:place=true) {
    if(c<0 || c>=CAMP_COUNT || CarFleetID[c] || DownUntil[p] ||
        (place && PlayerCamp(p)!=c) || !BeginPlayer(p)) return false;
    if(Scalar("SELECT count(*) FROM vehicles WHERE destroyed=0 AND id NOT IN(SELECT vehicle_id FROM vehicle_garage WHERE parked=1);")>=ROAD_FLEET_LIMIT ||
        LivingStock(c,7)<8 || LivingStock(c,6)<8 || LivingStock(c,4)<2) return Rollback();
    new Float:x,Float:y,Float:z;
    if(!FieldCampParking(c,x,y,z)) return Rollback();
    new v=CreateVehicle(525,x,y,z,180.0,6,6,-1),stable;
    if(v==INVALID_VEHICLE_ID) return Rollback();
    new bool:ok=FieldStageVehicle(v,525,x,y,z,180.0,false,stable),q[240];
    if(ok) {
        format(q,sizeof q,"INSERT INTO vehicle_fleets VALUES(%d,%d,%d,1);",c,stable,Account[p]);
        ok=SQL(q) && LivingSpendStock(c,7,8) && LivingSpendStock(c,6,8) && LivingSpendStock(c,4,2) && CommitPlayer(p,"vehicle_fleet_funded");
    }
    if(!ok) {DestroyVehicle(v);return Rollback();}
    return FieldFinishVehicle(v,stable);
}
stock bool:FieldFleetRestore(p,c,bool:place=true) {
    if(c<0 || c>=CAMP_COUNT || !CarFleetID[c] || CarFleetCaptain[c]!=Account[p] ||
        CarByID(CarFleetID[c])!=INVALID_VEHICLE_ID || (place && PlayerCamp(p)!=c) ||
        DownUntil[p] || !BeginPlayer(p)) return false;
    if(Scalar("SELECT count(*) FROM vehicles WHERE destroyed=0 AND id NOT IN(SELECT vehicle_id FROM vehicle_garage WHERE parked=1);")>=ROAD_FLEET_LIMIT ||
        LivingStock(c,7)<4 || LivingStock(c,6)<4 || LivingStock(c,4)<1) return Rollback();
    new Float:x,Float:y,Float:z;
    if(!FieldCampParking(c,x,y,z)) return Rollback();
    new q[440];format(q,sizeof q,"UPDATE vehicles SET destroyed=0,health=820,engine=75,battery=60,tyres=80,fuel=35,x=%.5f,y=%.5f,z=%.5f,angle=180,locked=1 WHERE id=%d AND destroyed=1;",x,y,z,CarFleetID[c]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    new v=CreateVehicle(525,x,y,z,180.0,6,6,-1);
    if(v==INVALID_VEHICLE_ID) return Rollback();
    if(!LivingSpendStock(c,7,4) || !LivingSpendStock(c,6,4) || !LivingSpendStock(c,4,1) || !CommitPlayer(p,"vehicle_fleet_restored")) {
        DestroyVehicle(v);return Rollback();
    }
    return FieldFinishVehicle(v,CarFleetID[c]);
}
stock bool:FieldFleetToggle(p,c,bool:place=true) {
    if(c<0 || c>=CAMP_COUNT || !CarFleetID[c] || CarFleetCaptain[c]!=Account[p] ||
        (place && PlayerCamp(p)!=c) || DownUntil[p] || !BeginPlayer(p)) return false;
    new q[235];
    format(q,sizeof q,"UPDATE vehicle_fleets SET open=1-open WHERE camp=%d AND manager=%d;",c,Account[p]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || !CommitPlayer(p,"vehicle_fleet_policy")) return Rollback();
    CarFleetPublic[c]=1-CarFleetPublic[c];
    new v=CarByID(CarFleetID[c]);
    if(v!=INVALID_VEHICLE_ID) VFleetOpen[v]=CarFleetPublic[c]!=0;
    return true;
}
stock FieldRescueStatus(s) {
    if(!CarRescueID[s]) return 0;
    new v=CarByID(CarRescueID[s]);
    return v!=INVALID_VEHICLE_ID && !VDead[v] && !VOwner[v] ? 1:2;
}
stock FieldRescueSpot(s,&Float:x,&Float:y,&Float:z,&Float:angle) {
    for(new n;n<2;n++) if(RoadSpawnPoint(CarRescueSlots[s]*ROAD_CARS_PER_LOCATION+n,x,y,z,angle) &&
        FieldVehicleSpace(x,y,z)) return 1;
    new loc=CarRescueSlots[s];
    for(new n;n<8;n++) {
        x=WorldLocation[loc][0]+floatsin(float(n*45),degrees)*28.0;
        y=WorldLocation[loc][1]+floatcos(float(n*45),degrees)*28.0;
        angle=float(n*45);
        if(TerrainWalkable(x,y,z) && CampPerimeter(x,y,65.0)<0 && FieldVehicleSpace(x,y,z+0.9)) {
            z+=0.9;return 1;
        }
    }
    return 0;
}
stock bool:FieldRescueStart(p,s,bool:place=true) {
    if(s<0 || s>=sizeof CarRescueNames || DownUntil[p] || (place && PlayerCamp(p)<0) || FieldRescueStatus(s)==1 ||
        CarRescueCooldown[s]>gettime() || !BeginPlayer(p)) return false;
    if(Scalar("SELECT count(*) FROM vehicles WHERE destroyed=0 AND id NOT IN(SELECT vehicle_id FROM vehicle_garage WHERE parked=1);")>=ROAD_FLEET_LIMIT) return Rollback();
    new Float:x,Float:y,Float:z,Float:a;
    if(!FieldRescueSpot(s,x,y,z,a)) return Rollback();
    new v=CreateVehicle(CarRescueModels[s],x,y,z,a,1,1,-1),stable;
    if(v==INVALID_VEHICLE_ID) return Rollback();
    new bool:ok=FieldStageVehicle(v,CarRescueModels[s],x,y,z,a,true,stable),q[430];
    if(ok) {
        format(q,sizeof q,"INSERT INTO vehicle_expeditions VALUES(%d,%d,%d,0,NULL) ON CONFLICT(site) DO UPDATE SET vehicle_id=excluded.vehicle_id,cooldown=excluded.cooldown,key_open=0,key_account=NULL;",s,stable,gettime()+1800);
        ok=SQL(q) && CommitPlayer(p,"rare_vehicle_started");
    }
    if(!ok) {DestroyVehicle(v);return Rollback();}
    return FieldFinishVehicle(v,stable);
}
stock bool:FieldRescueKeyPoint(s,&Float:x,&Float:y,&Float:z) {
    new slot=CarRescueSlots[s];
    if(RoadCacheActive[slot]) {
        x=RoadCachePos[slot][0];y=RoadCachePos[slot][1];z=RoadCachePos[slot][2];return true;
    }
    if(!FieldPointValid[slot]) return false;
    x=FieldPointPos[slot][0];y=FieldPointPos[slot][1];z=FieldPointPos[slot][2];return true;
}
stock bool:FieldRescueDrive(p,v) {
    if(!Auth[p] || v<=0 || v>=MAX_VEHICLES || !VehicleID[v] || VOwner[v] || VDead[v]) return false;
    for(new s;s<sizeof CarRescueID;s++) if(CarRescueID[s]==VehicleID[v] && CarRescueHolder[s]==Account[p]) return true;
    return false;
}
stock bool:FieldRescueOpen(p,s,bool:place=true) {
    if(s<0 || s>=sizeof CarRescueNames || FieldRescueStatus(s)!=1 || CarRescueKey[s] || DownUntil[p]) return false;
    new v=CarByID(CarRescueID[s]),Float:x,Float:y,Float:z;
    if(v==INVALID_VEHICLE_ID || !CarStopped(v) || VehicleOccupied(v) || VehicleInWorkshop(v) || (place &&
        (GetPlayerState(p)!=PLAYER_STATE_ONFOOT || World[p]!=0 || Inside[p]!=0 || !FieldRescueKeyPoint(s,x,y,z) ||
         !IsPlayerInRangeOfPoint(p,3.6,x,y,z))) || !BeginPlayer(p)) return false;
    if(!SnapshotVehicle(v)) return Rollback();
    new q[270];
    if(!CarRescueKey[s]) {
        format(q,sizeof q,"UPDATE vehicle_expeditions SET key_open=1,key_account=%d WHERE site=%d AND key_open=0;",Account[p],s);
        if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    }
    format(q,sizeof q,"UPDATE vehicles SET locked=0 WHERE id=%d AND owner_id IS NULL;",VehicleID[v]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || !CommitPlayer(p,"rare_vehicle_key")) return Rollback();
    VRevision[v]++;CarRescueKey[s]=1;CarRescueHolder[s]=Account[p];VLocked[v]=false;
    return true;
}
stock bool:FieldIsTowing(v) {
    return v>0 && v<MAX_VEHICLES && (VTowTarget[v]>0 || VTowSource[v]>0);
}
stock FieldTowRelease(tow) {
    if(tow<=0 || tow>=MAX_VEHICLES || !VTowTarget[tow]) return 0;
    new target=VTowTarget[tow],stable=VTowStamp[tow];
    if(IsValidVehicle(tow)) DetachTrailerFromVehicle(tow);
    VTowTarget[tow]=0;VTowStamp[tow]=0;
    if(target<MAX_VEHICLES && VTowSource[target]==tow) {
        VTowSource[target]=0;
        if(Healthy && VehicleID[target]==stable && IsValidVehicle(target) && !VDead[target]) SaveVehicle(target);
    }
    return 1;
}
stock FieldTowVehicleGone(v) {
    if(VTowSource[v]) FieldTowRelease(VTowSource[v]);
    FieldTowRelease(v);
}
stock FieldTowTarget(p,tow) {
    new Float:x,Float:y,Float:z,Float:best=145.0,target=INVALID_VEHICLE_ID;
    GetVehiclePos(tow,x,y,z);
    for(new v=1;v<MAX_VEHICLES;v++) if(v!=tow && CarStopped(v) && GetVehicleVirtualWorld(v)==0 &&
        !FieldIsTowing(v) && !VehicleOccupied(v) && FieldCanService(p,v)) {
        new Float:a,Float:b,Float:c;GetVehiclePos(v,a,b,c);
        new Float:distance=(a-x)*(a-x)+(b-y)*(b-y)+(c-z)*(c-z);
        if(distance<best) {target=v;best=distance;}
    }
    return target;
}
stock bool:FieldTowConnect(p,tow,target,mode,bool:place=true) {
    if(tow==target || !CarStopped(tow) || !CarStopped(target) || (VModel[tow]!=525 && !ModWinch(tow)) ||
        FieldIsTowing(tow) || FieldIsTowing(target) || !CanDriveCar(p,tow) ||
        !FieldCanService(p,target) || VehicleInWorkshop(tow) || VehicleInWorkshop(target) ||
        VehicleOccupied(target) || DownUntil[p] ||
        (place && (World[p]!=0 || Inside[p]!=0 ||
        ((GetPlayerState(p)!=PLAYER_STATE_DRIVER || GetPlayerVehicleID(p)!=tow) && !CarJobNear(p,tow))))) return false;
    if(GetVehicleVirtualWorld(tow)!=0 || GetVehicleVirtualWorld(target)!=0) return false;
    new Float:x,Float:y,Float:z,Float:a,Float:b,Float:c,Float:targetAngle;
    GetVehiclePos(tow,x,y,z);GetVehiclePos(target,a,b,c);
    if((x-a)*(x-a)+(y-b)*(y-b)+(z-c)*(z-c)>145.0 ||
        CampBoundaryXY(x,y)!=CampBoundaryXY(a,b)) return false;
    if(mode) {
        new Float:angle,Float:ground;
        GetVehicleZAngle(tow,angle);
        new Float:wx=x+floatsin(angle,degrees)*6.2,Float:wy=y-floatcos(angle,degrees)*6.2;
        if(!TerrainWalkable(wx,wy,ground) || floatabs(ground+0.9-z)>2.0 || CampBoundaryXY(wx,wy)!=CampBoundaryXY(x,y)) return false;
        // Controlled alignment avoids dropping the vehicle through an uneven slope.
        if(!FieldVehicleSpace(wx,wy,ground+0.9) &&
           (wx-a)*(wx-a)+(wy-b)*(wy-b)>9.0) return false;
        GetVehicleZAngle(target,targetAngle);
        SetVehiclePos(target,wx,wy,ground+0.9);
        SetVehicleZAngle(target,angle);
    }
    if(!AttachTrailerToVehicle(target,tow)) {
        if(mode) {SetVehiclePos(target,a,b,c);SetVehicleZAngle(target,targetAngle);}
        return false;
    }
    VTowTarget[tow]=target;VTowStamp[tow]=VehicleID[target];VTowSource[target]=tow;
    return SaveVehicle(target);
}
stock FieldTowTick() {
    for(new tow=1;tow<MAX_VEHICLES;tow++) if(VTowTarget[tow]) {
        new target=VTowTarget[tow];
        if(!IsValidVehicle(tow) || VDead[tow] || !IsValidVehicle(target) || VDead[target] ||
            VehicleID[target]!=VTowStamp[tow] || GetVehicleTrailer(tow)!=target) {FieldTowRelease(tow);continue;}
        new Float:x,Float:y,Float:z,Float:a,Float:b,Float:c;
        GetVehiclePos(tow,x,y,z);GetVehiclePos(target,a,b,c);
        if((x-a)*(x-a)+(y-b)*(y-b)+(z-c)*(z-c)>250.0 ||
            CampBlocksCrossing(a,b,x,y,z)) {FieldTowRelease(tow);continue;}
        GetVehicleVelocity(tow,x,y,z);
        new Float:speed=floatsqroot(x*x+y*y);
        new Float:limit=0.48*ModPull(tow);
        if(speed>limit) SetVehicleVelocity(tow,x*limit/speed,y*limit/speed,z);
    }
}
stock bool:FieldMobileService(p,van,target) {
    if(!CarStopped(van) || (VFieldBuild[van]!=3 && !ModCharger(van)) || !CanDriveCar(p,van) || !CarJobNear(p,van) ||
        !CarStopped(target) || !FieldCanService(p,target) || FieldIsTowing(target) ||
        GetVehicleVirtualWorld(target)!=0 || target==van || DownUntil[p]) return false;
    new Float:x,Float:y,Float:z;
    GetVehiclePos(target,x,y,z);
    if(!IsPlayerInRangeOfPoint(p,13.0,x,y,z)) return false;
    return FieldRepair(p,target,2,false);
}
stock FieldCrewMark(p) {
    if(!FieldWaypointActive[p] || !Auth[p] || DownUntil[p] || GetPlayerState(p)!=PLAYER_STATE_PASSENGER ||
        GetPlayerVirtualWorld(p)!=0 || VNavAfter[p]>gettime()) return 0;
    new v=GetPlayerVehicleID(p),forwarded;
    if(v<=0 || v>=MAX_VEHICLES || !VehicleID[v] || VDead[v]) return 0;
    for(new peer;peer<MAX_PLAYERS;peer++) if(peer!=p && Auth[peer] && Spawned[peer] && GetPlayerVehicleID(peer)==v) {
        if(FieldWaypoint(peer,FieldWaypointPos[p][0],FieldWaypointPos[p][1],FieldWaypointPos[p][2],FieldWaypointRadius[p],FieldWaypointName[p])) {
            HudNotice(peer,"Штурман передал экипажу новую точку.");
            forwarded++;
        }
    }
    if(forwarded) {VNavAfter[p]=gettime()+8;}
    return forwarded;
}
stock FieldObserveOwned(p) {
    if(!Auth[p] || World[p]!=0 || Inside[p]!=0) return 0;
    new q[475],now=gettime();
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v] && VOwner[v]==Account[p] && !VDead[v] && IsValidVehicle(v) && GetVehicleVirtualWorld(v)==0) {
        new Float:x,Float:y,Float:z;GetVehiclePos(v,x,y,z);
        if(!IsPlayerInRangeOfPoint(p,29.0,x,y,z)) continue;
        new Float:dx=x-VSeenPoint[v][0],Float:dy=y-VSeenPoint[v][1];
        if(VSeenTime[v]>now-60 && dx*dx+dy*dy<200.0) continue;
        if(!FieldEnsureVehicle(v)) return 0;
        format(q,sizeof q,"UPDATE vehicle_fieldwork SET sighted=%d,seen_x=%.5f,seen_y=%.5f,seen_z=%.5f WHERE vehicle_id=%d;",now,x,y,z,VehicleID[v]);
        if(!SQL(q)) return 0;
        VSeenTime[v]=now;VSeenPoint[v][0]=x;VSeenPoint[v][1]=y;VSeenPoint[v][2]=z;
    }
    return 1;
}
stock bool:FieldLocateOwned(p,stable) {
    FieldObserveOwned(p);
    new q[475];
    format(q,sizeof q,"SELECT v.x,v.y,v.z,g.parked,f.sighted,f.seen_x,f.seen_y,f.seen_z FROM vehicles v JOIN vehicle_garage g ON g.vehicle_id=v.id LEFT JOIN vehicle_fieldwork f ON f.vehicle_id=v.id WHERE v.id=%d AND v.owner_id=%d;",stable,Account[p]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || !DB_GetRowCount(r) || DB_GetFieldInt(r,3)) {if(r) DB_FreeResultSet(r);return false;}
    new column=DB_GetFieldInt(r,4)>0 ? 5:0;
    new msg[100];format(msg,sizeof msg,"Последнее известное место машины №%d",stable);
    new bool:ok=FieldWaypoint(p,DB_GetFieldFloat(r,column),DB_GetFieldFloat(r,column+1),DB_GetFieldFloat(r,column+2),6.0,msg);
    DB_FreeResultSet(r);
    if(ok) HudNotice(p,msg);
    return ok;
}
