new VKeyEpoch[MAX_VEHICLES],VRebuilt[MAX_VEHICLES];
new CarJob[MAX_PLAYERS],CarJobStable[MAX_PLAYERS],CarJobEpoch[MAX_PLAYERS],CarJobUntil[MAX_PLAYERS];
new HackStable[MAX_PLAYERS],HackEpoch[MAX_PLAYERS],HackUntil[MAX_PLAYERS];
stock bool:LoadCarSecurity(v) {
    new q[250];
    format(q,sizeof q,"INSERT OR IGNORE INTO vehicle_security(vehicle_id,rebuilt) VALUES(%d,%d);",VehicleID[v],VOwner[v]>0);
    if(!SQL(q)) return false;
    format(q,sizeof q,"INSERT OR IGNORE INTO vehicle_garage(vehicle_id) VALUES(%d);",VehicleID[v]);
    if(!SQL(q)) return false;
    format(q,sizeof q,"SELECT epoch,rebuilt FROM vehicle_security WHERE vehicle_id=%d;",VehicleID[v]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || DB_GetRowCount(r)!=1) {
        if(r) DB_FreeResultSet(r);
        FailClosed("vehicle security");
        return false;
    }
    VKeyEpoch[v]=DB_GetFieldInt(r,0);
    VRebuilt[v]=DB_GetFieldInt(r,1);
    DB_FreeResultSet(r);
    return LoadFieldVehicle(v);
}
stock bool:LoadAllCarSecurity() {
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v] && !LoadCarSecurity(v)) return false;
    return true;
}
stock bool:HasCarKey(playerid,v) {
    if(v<=0 || v>=MAX_VEHICLES || !VehicleID[v] || !VOwner[v] || !Auth[playerid]) return false;
    new q[250];
    format(q,sizeof q,"SELECT count(*) FROM vehicle_keys JOIN vehicle_security USING(vehicle_id) WHERE vehicle_id=%d AND account_id=%d AND vehicle_keys.epoch=vehicle_security.epoch;",VehicleID[v],Account[playerid]);
    return Scalar(q)==1;
}
stock bool:CarTemporaryDrive(p,v) {
    return v>0 && v<MAX_VEHICLES && VehicleID[v] && !VDead[v] &&
        ((HackStable[p]==VehicleID[v] && HackEpoch[p]==VKeyEpoch[v] && HackUntil[p]>gettime()) || FieldRescueDrive(p,v));
}
stock bool:CanDriveCar(playerid,v) {
    return HasCarKey(playerid,v) || FieldHasRole(playerid,v,FIELD_DRIVE) || CarTemporaryDrive(playerid,v);
}
stock bool:CarAccess(playerid,v) {
    return v>0 && v<MAX_VEHICLES && VehicleID[v] && !VDead[v] && (!VLocked[v] || HasCarKey(playerid,v) || FieldHasRole(playerid,v,FIELD_DRIVE));
}
stock LockpickCount(playerid) {
    new q[180];
    format(q,sizeof q,"SELECT qty FROM lockpick_tools WHERE account_id=%d;",Account[playerid]);
    return Scalar(q);
}
stock bool:CraftLockpick(playerid,bool:checkPlace=true) {
    if(DownUntil[playerid] || (checkPlace && (NearBase(playerid)==0 || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT)) || !BeginPlayer(playerid)) return false;
    if(LockpickCount(playerid)>=5 || ItemQty(playerid,8)<1 || !Spend(playerid,6,2) || !Spend(playerid,7,1) || BagSize(playerid)>=20) return Rollback();
    new q[250];
    format(q,sizeof q,"INSERT INTO lockpick_tools VALUES(%d,1) ON CONFLICT(account_id) DO UPDATE SET qty=qty+1;",Account[playerid]);
    if(!SQL(q) || !CommitPlayer(playerid,"craft_lockpick")) return Rollback();
    return true;
}
stock CarByID(stable) {
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v]==stable && IsValidVehicle(v)) return v;
    return INVALID_VEHICLE_ID;
}
stock ActiveOwned(account) {
    new q[250];
    format(q,sizeof q,"SELECT count(*) FROM vehicles JOIN vehicle_garage ON vehicle_id=id WHERE owner_id=%d AND destroyed=0 AND parked=0;",account);
    return Scalar(q);
}
stock bool:CarJobNear(playerid,v) {
    return CarStopped(v) && GetPlayerState(playerid)==PLAYER_STATE_ONFOOT && GetPlayerInterior(playerid)==0 && GetPlayerVirtualWorld(playerid)==0 && NearestVehicle(playerid)==v;
}
stock bool:ConsumeLockpick(playerid) {
    if(!BeginPlayer(playerid)) return false;
    new q[250];format(q,sizeof q,"UPDATE lockpick_tools SET qty=qty-1 WHERE account_id=%d AND qty>0;",Account[playerid]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || !CommitPlayer(playerid,"breakin_start")) return Rollback();return true;
}
stock bool:BeginCarJob(playerid,v,kind) {
    if(kind<1 || kind>3 || CarJob[playerid] || DownUntil[playerid] || !CarJobNear(playerid,v) || VehicleInWorkshop(v)) return false;
    if(kind==1) {
        if(VFleetCamp[v] || HasCarKey(playerid,v) || !VLocked[v] || !ConsumeLockpick(playerid)) return false;
        new e,l,a,d,b,t,o;
        GetVehicleParamsEx(v,e,l,a,d,b,t,o);
        if(VLocked[v]) {
            SetVehicleParamsEx(v,e,l,1,d,b,t,o);
            AlarmUntil[v]=gettime()+45;
            new Float:x,Float:y,Float:z;
            GetVehiclePos(v,x,y,z);
            EmitNoise(1000+v,x,y,z,132.0,20);
        }
    }
    else if(kind==3) {if(VFleetCamp[v] || VLocked[v] || HasCarKey(playerid,v)) return false;}
    else if(VFleetCamp[v] || VOwner[v] || ActiveOwned(Account[playerid])>=2 || !CarTemporaryDrive(playerid,v) || ItemQty(playerid,8)<1 || ItemQty(playerid,7)<2 || ItemQty(playerid,6)<2) return false;
    CarJob[playerid]=kind;
    CarJobStable[playerid]=VehicleID[v];
    CarJobEpoch[playerid]=VKeyEpoch[v];
    CarJobUntil[playerid]=gettime()+(kind==3 ? 7:kind==1 ? (Role[playerid]==2 ? 12:20):15);
    Search[playerid]=-1;
    RepairTarget[playerid]=0;
    RussianChat(playerid,COLOR,kind==2 ? "Изготавливаю ключ. Оставайся у машины.":kind==1 ? "Взлом двери начат. Оставайся у машины.":"Подключаю зажигание. Оставайся рядом 7 секунд.");
    return true;
}
stock bool:FinishCarJob(playerid,v,kind,epoch,bool:checkPlace=true) {
    if(checkPlace && (CarJob[playerid]!=kind || CarJobStable[playerid]!=VehicleID[v] || CarJobUntil[playerid]>gettime())) return false;
    if((kind<1 || kind>3) || !CarStopped(v) || VFleetCamp[v] || VKeyEpoch[v]!=epoch || DownUntil[playerid] || VehicleInWorkshop(v) || (checkPlace && !CarJobNear(playerid,v)) || !BeginPlayer(playerid)) return false;
    if(!SnapshotVehicle(v)) return Rollback();
    new q[450];
    if(kind==1) {
        if(!VLocked[v]) return Rollback();
        format(q,sizeof q,"UPDATE vehicle_security SET broken=1 WHERE vehicle_id=%d AND epoch=%d;",VehicleID[v],epoch);
        if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
        format(q,sizeof q,"UPDATE vehicles SET locked=0 WHERE id=%d;",VehicleID[v]);
        if(!SQL(q) || !CommitPlayer(playerid,"breakin_complete")) return Rollback();
        VRevision[v]++;
        VLocked[v]=false;
        if(checkPlace) HudNotice(playerid,"Дверь открыта. Через Alt подключи зажигание.");
    }
    else if(kind==3) {
        if(VLocked[v] || HasCarKey(playerid,v) || !CommitPlayer(playerid,"road_ignition")) return Rollback();
        VRevision[v]++;
        HackStable[playerid]=VehicleID[v];
        HackEpoch[playerid]=epoch;
        HackUntil[playerid]=gettime()+600;
        if(checkPlace) HudNotice(playerid,"Зажигание подключено на 10 минут. Для владения сделай ключ.");
    }
    else {
        if(VOwner[v] || ActiveOwned(Account[playerid])>=2 || !CarTemporaryDrive(playerid,v) || ItemQty(playerid,8)<1 || !Spend(playerid,7,2) || !Spend(playerid,6,2)) return Rollback();
        format(q,sizeof q,"UPDATE vehicles SET owner_id=%d,locked=1 WHERE id=%d AND owner_id IS NULL;",Account[playerid],VehicleID[v]);
        if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
        format(q,sizeof q,"UPDATE vehicle_security SET epoch=epoch+1,rebuilt=1,broken=0 WHERE vehicle_id=%d AND epoch=%d;",VehicleID[v],epoch);
        if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
        format(q,sizeof q,"DELETE FROM vehicle_keys WHERE vehicle_id=%d;",VehicleID[v]);
        if(!SQL(q)) return Rollback();
        format(q,sizeof q,"INSERT INTO vehicle_keys VALUES(%d,%d,%d);",VehicleID[v],Account[playerid],epoch+1);
        if(!SQL(q) || !CommitPlayer(playerid,"craft_master_key")) return Rollback();
        VRevision[v]++;
        VOwner[v]=Account[playerid];
        VLocked[v]=true;
        VRebuilt[v]=1;
        VKeyEpoch[v]++;
        HackUntil[playerid]=0;
    }
    new e,l,a,d,b,t,o;
    GetVehicleParamsEx(v,e,l,a,d,b,t,o);
    SetVehicleParamsEx(v,0,l,a,VLocked[v],b,t,o);
    return true;
}
stock TickCarJob(playerid) {
    if(!CarJob[playerid]) return 0;
    new v=CarByID(CarJobStable[playerid]);
    if(v==INVALID_VEHICLE_ID || !CarJobNear(playerid,v) || VKeyEpoch[v]!=CarJobEpoch[playerid] || DownUntil[playerid]) {
        CarJob[playerid]=0;
        HudNotice(playerid,"Работа с машиной прервана: вернись к ней пешком.");
        return 0;
    }
    if(gettime()>=CarJobUntil[playerid]) {
        new kind=CarJob[playerid];
        Message(playerid,FinishCarJob(playerid,v,kind,CarJobEpoch[playerid]));
        CarJob[playerid]=0;
    }
    return 1;
}
stock bool:GiveCarKey(playerid,v,peer,bool:checkPlace=true) {
    if(peer<0 || peer>=MAX_PLAYERS || peer==playerid || !Auth[peer] || !CarStopped(v) || VOwner[v]!=Account[playerid] || !HasCarKey(playerid,v) || VehicleInWorkshop(v) || (checkPlace && (!CarJobNear(playerid,v) || !TeamNear(playerid,peer))) || !BeginPlayer(playerid)) return false;
    new q[300];
    format(q,sizeof q,"INSERT OR IGNORE INTO vehicle_keys VALUES(%d,%d,%d);",VehicleID[v],Account[peer],VKeyEpoch[v]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || ItemQty(playerid,8)<1 || !Spend(playerid,6,1) || !CommitPlayer(playerid,"give_car_key")) return Rollback();
    return true;
}
stock bool:RekeyCar(playerid,v,bool:checkPlace=true) {
    if(!CarStopped(v) || VOwner[v]!=Account[playerid] || VehicleInWorkshop(v) || (checkPlace && !CarJobNear(playerid,v)) || !BeginPlayer(playerid)) return false;
    if(ItemQty(playerid,8)<1 || !Spend(playerid,7,1) || !Spend(playerid,6,1) || !SnapshotVehicle(v)) return Rollback();
    new q[300];
    format(q,sizeof q,"UPDATE vehicle_security SET epoch=epoch+1,broken=0,rebuilt=1 WHERE vehicle_id=%d;",VehicleID[v]);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"DELETE FROM vehicle_keys WHERE vehicle_id=%d;",VehicleID[v]);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"INSERT INTO vehicle_keys VALUES(%d,%d,%d);",VehicleID[v],Account[playerid],VKeyEpoch[v]+1);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"UPDATE vehicles SET locked=1 WHERE id=%d;",VehicleID[v]);
    if(!SQL(q) || !CommitPlayer(playerid,"rekey_car")) return Rollback();
    VRevision[v]++;
    VKeyEpoch[v]++;
    VLocked[v]=true;
    new e,l,a,d,b,t,o;
    GetVehicleParamsEx(v,e,l,a,d,b,t,o);
    SetVehicleParamsEx(v,0,l,a,1,b,t,o);
    return true;
}
stock bool:RevokeCarKey(playerid,v,account) {
    if(account<=0 || account==Account[playerid] || !CarStopped(v) || VOwner[v]!=Account[playerid] || !CarJobNear(playerid,v) || !BeginPlayer(playerid)) return false;
    new q[250];
    format(q,sizeof q,"DELETE FROM vehicle_keys WHERE vehicle_id=%d AND account_id=%d;",VehicleID[v],account);
    if(!SQL(q)) return Rollback();
    new legacy=Scalar("SELECT changes();");
    format(q,sizeof q,"DELETE FROM vehicle_role_keys WHERE vehicle_id=%d AND account_id=%d;",VehicleID[v],account);
    if(!SQL(q) || legacy+Scalar("SELECT changes();")<1 || !CommitPlayer(playerid,"revoke_car_key")) return Rollback();
    return true;
}
stock ShowCarKeys(playerid,v) {
    if(v==INVALID_VEHICLE_ID || VOwner[v]!=Account[playerid]) return 0;
    new q[250];
    format(q,sizeof q,"SELECT account_id FROM vehicle_keys WHERE vehicle_id=%d AND epoch=%d;",VehicleID[v],VKeyEpoch[v]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r) return 0;
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        new msg[320];
        format(msg,sizeof msg,"Владелец ключа: аккаунт №%d",DB_GetFieldInt(r,0));
        RussianChat(playerid,COLOR,msg);
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    return 1;
}
