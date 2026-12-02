#define CAR_BUILD_COUNT 6
#define GARAGE_FIELD_PAGE 55
#define CAR_FIELD_PAGE 56
#define CAR_BUILD_PAGE 57
#define CAR_BUILD_CONFIRM 58
#define CAR_FLEET_PAGE 59
#define CAR_EXPEDITION_PAGE 60
#define CAR_ROLES_PAGE 61
#define CAR_CREW_PAGE 62

new VFleetManager[MAX_VEHICLES],bool:VFleetOpen[MAX_VEHICLES];
new VPayloadWeight[MAX_VEHICLES],VDonorMask[MAX_VEHICLES],Float:VSeenPoint[MAX_VEHICLES][3],VSeenTime[MAX_VEHICLES];
new const CarBuildName[][]={"Без комплекта","Разведчик","Грузовая","Сервисная","Экспедиционная","Эвакуационная"};
new const CarBuildParts[]={0,2,4,4,3,4};
new const CarBuildScrap[]={0,2,4,3,3,2};
new const CarBuildCargo[]={0,0,12,4,0,-4};
new const Float:CarBuildFuel[]={1.00,0.89,1.17,1.08,0.94,1.06};
new const CarBuildNoise[]={62,41,72,64,55,64};
new VNavAfter[MAX_PLAYERS],VTowTarget[MAX_VEHICLES],VTowStamp[MAX_VEHICLES],VTowSource[MAX_VEHICLES];

stock bool:LoadFieldVehicle(v) {
    BlackoutVehicleReset(v);VisualCarClear(v);
    new q[420];
    format(q,sizeof q,"SELECT build,salvage,sighted,seen_x,seen_y,seen_z,tyre_mask FROM vehicle_fieldwork WHERE vehicle_id=%d;",VehicleID[v]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r) return false;
    VFieldBuild[v]=0;VDonorMask[v]=0;VSeenTime[v]=0;
    if(DB_GetRowCount(r)) {
        VFieldBuild[v]=DB_GetFieldInt(r,0);VDonorMask[v]=DB_GetFieldInt(r,1);VSeenTime[v]=DB_GetFieldInt(r,2);
        for(new axis;axis<3;axis++) VSeenPoint[v][axis]=DB_GetFieldFloat(r,axis+3);
        new mask=DB_GetFieldInt(r,6);
        if(mask) UpdateVehicleDamageStatus(v,VEHICLE_PANEL_STATUS:0,VEHICLE_DOOR_STATUS:0,VEHICLE_LIGHT_STATUS:0,VEHICLE_TYRE_STATUS:mask);
    }
    DB_FreeResultSet(r);
    format(q,sizeof q,"SELECT camp,manager,open FROM vehicle_fleets WHERE vehicle_id=%d;",VehicleID[v]);
    r=DB_ExecuteQuery(Database,q);
    if(!r) return false;
    VFleetCamp[v]=0;VFleetManager[v]=0;VFleetOpen[v]=false;
    if(DB_GetRowCount(r)) {
        VFleetCamp[v]=DB_GetFieldInt(r,0)+1;
        VFleetManager[v]=DB_GetFieldInt(r,1);VFleetOpen[v]=DB_GetFieldInt(r,2)!=0;
    }
    DB_FreeResultSet(r);
    format(q,sizeof q,"SELECT COALESCE(sum(qty),0) FROM vehicle_cargo WHERE vehicle_id=%d;",VehicleID[v]);
    VPayloadWeight[v]=Scalar(q);
    VTowTarget[v]=0;VTowSource[v]=0;VTowStamp[v]=0;
    return ModLoad(v);
}
stock bool:FieldHasRole(p,v,rights) {
    if(!Auth[p] || v<=0 || v>=MAX_VEHICLES || !VehicleID[v] || VDead[v]) return false;
    if(VFleetCamp[v] && (VFleetOpen[v] || VFleetManager[v]==Account[p])) return true;
    if(!VOwner[v] && !VFleetCamp[v]) return false;
    new q[280];
    format(q,sizeof q,"SELECT rights FROM vehicle_role_keys WHERE vehicle_id=%d AND account_id=%d AND epoch=%d;",VehicleID[v],Account[p],VKeyEpoch[v]);
    new access=Scalar(q);
    return access>0 && (access & rights)==rights;
}
stock bool:FieldCanManage(p,v) {
    return Auth[p] && v>0 && v<MAX_VEHICLES && VehicleID[v] &&
        ((VOwner[v]>0 && VOwner[v]==Account[p]) || (VFleetCamp[v] && VFleetManager[v]==Account[p]));
}
stock bool:CanUseCarTrunk(p,v) {
    if(v<=0 || v>=MAX_VEHICLES || !VehicleID[v] || VDead[v] || !Auth[p]) return false;
    if(HasCarKey(p,v) || FieldHasRole(p,v,FIELD_TRUNK)) return true;
    return !VOwner[v] && !VFleetCamp[v] && !VLocked[v];
}
stock bool:FieldRoleAssign(p,v,account,rights,bool:place=true) {
    if(rights<0 || rights>FIELD_BOTH || account<=0 || account==Account[p] || !FieldCanManage(p,v) ||
        !CarStopped(v) || VehicleInWorkshop(v) || (place && !CarJobNear(p,v)) || !BeginPlayer(p)) return false;
    new q[430];
    format(q,sizeof q,"SELECT count(*) FROM accounts WHERE id=%d;",account);
    if(Scalar(q)!=1) return Rollback();
    // Replacing a legacy duplicate must also remove its unrestricted rights.
    format(q,sizeof q,"DELETE FROM vehicle_keys WHERE vehicle_id=%d AND account_id=%d;",VehicleID[v],account);
    if(!SQL(q)) return Rollback();
    if(rights) format(q,sizeof q,"INSERT INTO vehicle_role_keys VALUES(%d,%d,%d,%d) ON CONFLICT(vehicle_id,account_id) DO UPDATE SET epoch=excluded.epoch,rights=excluded.rights;",VehicleID[v],account,VKeyEpoch[v],rights);
    else format(q,sizeof q,"DELETE FROM vehicle_role_keys WHERE vehicle_id=%d AND account_id=%d;",VehicleID[v],account);
    if(!SQL(q) || !CommitPlayer(p,"vehicle_role_set")) return Rollback();
    return true;
}
stock FieldSpareCount(p) {
    new q[150];format(q,sizeof q,"SELECT qty FROM vehicle_spares WHERE account_id=%d;",Account[p]);
    return Scalar(q);
}
stock Float:FieldFuelFactor(v) {return CarBuildFuel[VFieldBuild[v]];}
stock FieldCargoBonus(v) {return CarBuildCargo[VFieldBuild[v]];}
stock FieldCargoChange(v,change) {VPayloadWeight[v]+=change;}
stock ModBaseNoise(v) {return VMods[v][2] ? 29:CarBuildNoise[VFieldBuild[v]];}
stock FieldNoiseRadius(v) {return ModNoise(v,ModBaseNoise(v));}
stock bool:FieldIsDonor(v) {
    return !VOwner[v] && !VFleetCamp[v] && (VEngine[v]<35.0 || VHealth[v]<520.0) && !VLocked[v];
}
stock bool:FieldEnsureVehicle(v) {
    new q[180];format(q,sizeof q,"INSERT OR IGNORE INTO vehicle_fieldwork(vehicle_id) VALUES(%d);",VehicleID[v]);
    return SQL(q);
}
stock bool:FieldSalvage(p,v,part,bool:place=true) {
    if(part<0 || part>2 || !CarStopped(v) || VehicleInWorkshop(v) || !FieldIsDonor(v) || (VDonorMask[v] & (1<<part)) ||
        DownUntil[p] || (place && !CarJobNear(p,v)) || !BeginPlayer(p)) return false;
    if(ItemQty(p,8)<1 || BagSize(p)>=20 || !SnapshotVehicle(v) || !FieldEnsureVehicle(v)) return Rollback();
    new q[300],mask=VDonorMask[v] | (1<<part);
    switch(part) {
        case 0: {
            if(VBattery[v]<=0.0 || BatteryCount(p)>=2) return Rollback();
            format(q,sizeof q,"INSERT INTO battery_packs(account_id,charge) VALUES(%d,%.5f);",Account[p],VBattery[v]);
        }
        case 1: {
            if(VTyres[v]<20.0 || FieldSpareCount(p)>=3) return Rollback();
            format(q,sizeof q,"INSERT INTO vehicle_spares VALUES(%d,1) ON CONFLICT(account_id) DO UPDATE SET qty=qty+1;",Account[p]);
        }
        case 2: {
            if(!Grant(p,7,1)) return Rollback();
            format(q,sizeof q,"UPDATE vehicles SET engine=0 WHERE id=%d;",VehicleID[v]);
        }
    }
    if(!SQL(q)) return Rollback();
    if(part<2) {
        format(q,sizeof q,"UPDATE vehicles SET %s=0 WHERE id=%d;",part==0?"battery":"tyres",VehicleID[v]);
        if(!SQL(q)) return Rollback();
    }
    format(q,sizeof q,"UPDATE vehicle_fieldwork SET salvage=%d WHERE vehicle_id=%d;",mask,VehicleID[v]);
    if(!SQL(q) || !CommitPlayer(p,"vehicle_salvage")) return Rollback();
    VRevision[v]++;VDonorMask[v]=mask;
    if(part==0) VBattery[v]=0.0;
    else if(part==1) VTyres[v]=0.0;
    else VEngine[v]=0.0;
    return true;
}
stock bool:FieldCanService(p,v) {
    return v>0 && v<MAX_VEHICLES && VehicleID[v] && !VDead[v] &&
        (FieldCanManage(p,v) || (!VOwner[v] && !VFleetCamp[v] && !VLocked[v]) ||
         HasCarKey(p,v) || FieldHasRole(p,v,FIELD_DRIVE));
}
stock bool:FieldCraftSpare(p,bool:place=true) {
    if(DownUntil[p] || (place && !PoweredWorkshop(p)) || !BeginPlayer(p)) return false;
    if(FieldSpareCount(p)>=3 || BagSize(p)>=20 || ItemQty(p,8)<1 || !Spend(p,6,1) || !Spend(p,9,2)) return Rollback();
    new q[235];format(q,sizeof q,"INSERT INTO vehicle_spares VALUES(%d,1) ON CONFLICT(account_id) DO UPDATE SET qty=qty+1;",Account[p]);
    if(!SQL(q) || !CommitPlayer(p,"vehicle_spare_crafted")) return Rollback();
    return true;
}
stock bool:FieldRepair(p,v,part,bool:place=true) {
    if((part!=1 && part!=2) || !CarStopped(v) || VehicleInWorkshop(v) || !FieldCanService(p,v) ||
        DownUntil[p] || (place && !CarJobNear(p,v)) || !BeginPlayer(p)) return false;
    if(ItemQty(p,8)<1 || !SnapshotVehicle(v)) return Rollback();
    new q[330];
    if(part==1) {
        new VEHICLE_PANEL_STATUS:panels,VEHICLE_DOOR_STATUS:doors,VEHICLE_LIGHT_STATUS:lamps,VEHICLE_TYRE_STATUS:tyres;
        GetVehicleDamageStatus(v,panels,doors,lamps,tyres);
        if(VTyres[v]>=80.0 && !tyres) return Rollback();
        format(q,sizeof q,"UPDATE vehicle_spares SET qty=qty-1 WHERE account_id=%d AND qty>0;",Account[p]);
        if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
        format(q,sizeof q,"UPDATE vehicles SET tyres=MAX(tyres,85) WHERE id=%d;",VehicleID[v]);
        if(!SQL(q) || !FieldSetTyreMask(v,_:tyres & (_:tyres-1)) || !CommitPlayer(p,"vehicle_spare_installed")) return Rollback();
        if(VTyres[v]<85.0) VTyres[v]=85.0;
        if(tyres) UpdateVehicleDamageStatus(v,panels,doors,lamps,VEHICLE_TYRE_STATUS:(_:tyres & (_:tyres-1)));
    } else {
        if(VEngine[v]>=60.0 || !Spend(p,7,2) || !Spend(p,6,1)) return Rollback();
        format(q,sizeof q,"UPDATE vehicles SET engine=60 WHERE id=%d;",VehicleID[v]);
        if(!SQL(q) || !CommitPlayer(p,"vehicle_engine_patch")) return Rollback();
        VEngine[v]=60.0;
    }
    VRevision[v]++;
    return true;
}
stock bool:FieldSetBuild(p,v,build,bool:place=true) {
    if(build<0 || build>=CAR_BUILD_COUNT || !CarStopped(v) || !FieldCanManage(p,v) || VehicleInWorkshop(v) ||
        VFieldBuild[v]==build || DownUntil[p] || (place && (!CarJobNear(p,v) || !PoweredWorkshop(p))) ||
        !BeginPlayer(p)) return false;
    new q[290];
    format(q,sizeof q,"SELECT COALESCE(sum(qty),0) FROM vehicle_cargo WHERE vehicle_id=%d;",VehicleID[v]);
    if(Scalar(q)+WorldCargoSpace(v)>VehicleCapacity(v)-FieldCargoBonus(v)+CarBuildCargo[build] ||
        !SnapshotVehicle(v) || !FieldEnsureVehicle(v) || ItemQty(p,8)<1) return Rollback();
    if(build && (!Spend(p,7,CarBuildParts[build]) || !Spend(p,6,CarBuildScrap[build]))) return Rollback();
    format(q,sizeof q,"UPDATE vehicle_fieldwork SET build=%d WHERE vehicle_id=%d;",build,VehicleID[v]);
    if(!SQL(q) || !CommitPlayer(p,"vehicle_field_build")) return Rollback();
    VRevision[v]++;VFieldBuild[v]=build;
    return true;
}
stock FieldRangeKm(v,build) {
    new Float:rate=TuneFuelRate(v)*CarBuildFuel[build]/FieldFuelFactor(v);
    return floatround(VFuel[v]*0.2625/rate);
}

stock bool:FieldSetTyreMask(v,mask) {
    new q[285];format(q,sizeof q,"INSERT INTO vehicle_fieldwork(vehicle_id,tyre_mask) VALUES(%d,%d) ON CONFLICT(vehicle_id) DO UPDATE SET tyre_mask=excluded.tyre_mask;",VehicleID[v],mask&15);
    return SQL(q);
}
stock bool:FieldStageTyres(v) {
    if(VDead[v]) return true;
    new VEHICLE_PANEL_STATUS:panels,VEHICLE_DOOR_STATUS:doors,VEHICLE_LIGHT_STATUS:lights,VEHICLE_TYRE_STATUS:tyres;
    if(!GetVehicleDamageStatus(v,panels,doors,lights,tyres)) return true;
    new q[160];format(q,sizeof q,"SELECT tyre_mask FROM vehicle_fieldwork WHERE vehicle_id=%d;",VehicleID[v]);
    return Scalar(q)==(_:tyres & 15) || FieldSetTyreMask(v,_:tyres);
}
stock FieldDriveWear(v,Float:x,Float:y,Float:distance) {
    if(distance<0.1) return 0;
    new region=RegionAt(x,y),payload=VPayloadWeight[v]+WorldCargoSpace(v);
    VisualTravel(v,region,distance);
    ModTravel(v,distance,region==REGION_RURAL || region==REGION_DESERT,VTowTarget[v]>0,payload);
    new Float:load=VTowTarget[v] ? 1.9: 1.0+float(VPayloadWeight[v]+WorldCargoSpace(v))*0.8/float(VehicleCapacity(v));
    if(region==REGION_RURAL || region==REGION_DESERT) {
        VTyres[v]-=distance*(VFieldBuild[v]==4 ? 0.001:0.003)*load/ModTyreFactor(v)/ModSpringFactor(v);
        if(VTyres[v]<0.0) VTyres[v]=0.0;
    }
    if(load>1.0) {
        VEngine[v]-=distance*0.0015*load*ModHeat(v)*ModCargoWear(v)/ModSpringFactor(v);
        if(VEngine[v]<0.0) VEngine[v]=0.0;
    }
    return 1;
}
