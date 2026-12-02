new VMods[MAX_VEHICLES][3];
stock bool:LoadVehicleMods() {
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v]) {
        new q[200];format(q,sizeof q,"INSERT OR IGNORE INTO vehicle_mods(vehicle_id) VALUES(%d);",VehicleID[v]);if(!SQL(q)) return false;
        format(q,sizeof q,"SELECT rack,radiator,muffler FROM vehicle_mods WHERE vehicle_id=%d;",VehicleID[v]);new DBResult:r=DB_ExecuteQuery(Database,q);
        if(!r || DB_GetRowCount(r)!=1) {if(r) DB_FreeResultSet(r);FailClosed("vehicle modifications");return false;}
        for(new k;k<3;k++) VMods[v][k]=DB_GetFieldInt(r,k);DB_FreeResultSet(r);
    }
    return true;
}
stock VehicleCapacity(v) {return Capacity(VModel[v])+(VMods[v][0] ? 20:0)+FieldCargoBonus(v)+ModCargo(v);}
stock UpgradeKind(const name[]) {if(!strcmp(name,"rack",true)) return 0;if(!strcmp(name,"radiator",true)) return 1;if(!strcmp(name,"muffler",true)) return 2;return -1;}
stock bool:CarStopped(v) {if(v<=0 || v>=MAX_VEHICLES || !VehicleID[v] || VDead[v] || !IsValidVehicle(v)) return false;new Float:x,Float:y,Float:z;GetVehicleVelocity(v,x,y,z);return x*x+y*y+z*z<0.01;}
stock bool:UpgradeCar(playerid,v,kind,bool:checkPlace=true) {
    if(kind<0 || kind>2 || VehicleInWorkshop(v) || !CarStopped(v) || DownUntil[playerid] || VOwner[v]!=Account[playerid] || (checkPlace && (NearestVehicle(playerid)!=v || !PoweredWorkshop(playerid) || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT)) || !BeginPlayer(playerid)) return false;
    if(!SnapshotVehicle(v) || ItemQty(playerid,8)<1) return Rollback();
    new columns[3][]={"rack","radiator","muffler"},q[300];format(q,sizeof q,"UPDATE vehicle_mods SET %s=1 WHERE vehicle_id=%d AND %s=0;",columns[kind],VehicleID[v],columns[kind]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    if(kind==0 && (!Spend(playerid,5,3) || !Spend(playerid,6,4))) return Rollback();
    if(kind==1 && (!Spend(playerid,7,3) || !Spend(playerid,6,3))) return Rollback();
    if(kind==2 && (!Spend(playerid,7,2) || !Spend(playerid,9,2) || !Spend(playerid,6,2))) return Rollback();
    new details[80];format(details,sizeof details,"vehicle=%d;mod=%d",VehicleID[v],kind);if(!CommitPlayer(playerid,"vehicle_upgrade",details)) return Rollback();VRevision[v]++;VMods[v][kind]=1;return true;
}
stock BatteryCount(playerid) {new q[160];format(q,sizeof q,"SELECT count(*) FROM battery_packs WHERE account_id=%d;",Account[playerid]);return Scalar(q);}
stock bool:BatteryCraft(playerid,bool:checkPlace=true) {
    if(DownUntil[playerid] || (checkPlace && !PoweredWorkshop(playerid)) || !BeginPlayer(playerid)) return false;
    if(BatteryCount(playerid)>=2 || !Spend(playerid,7,2) || !Spend(playerid,6,1) || BagSize(playerid)>=20) return Rollback();
    new q[200];format(q,sizeof q,"INSERT INTO battery_packs(account_id,charge) VALUES(%d,100);",Account[playerid]);if(!SQL(q) || !CommitPlayer(playerid,"battery_craft")) return Rollback();return true;
}
stock bool:BatteryCharge(playerid,bool:checkPlace=true) {
    if(DownUntil[playerid] || (checkPlace && !PoweredWorkshop(playerid)) || !BeginPlayer(playerid)) return false;
    new q[300];format(q,sizeof q,"UPDATE battery_packs SET charge=100 WHERE id=(SELECT id FROM battery_packs WHERE account_id=%d AND charge<100 ORDER BY charge LIMIT 1);",Account[playerid]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || !Spend(playerid,4,1) || !CommitPlayer(playerid,"battery_charge")) return Rollback();return true;
}
stock bool:BatteryCar(playerid,v,bool:remove,bool:checkPlace=true) {
    if(VehicleInWorkshop(v) || !CarStopped(v) || DownUntil[playerid] || (remove ? VOwner[v]!=Account[playerid] : !FieldCanService(playerid,v)) || (checkPlace && (NearestVehicle(playerid)!=v || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT)) || !BeginPlayer(playerid)) return false;
    if(!SnapshotVehicle(v)) return Rollback();new q[350],Float:charge;
    if(remove) {
        if(VBattery[v]<=0.0 || BatteryCount(playerid)>=2 || BagSize(playerid)>=20) return Rollback();
        format(q,sizeof q,"INSERT INTO battery_packs(account_id,charge) VALUES(%d,%.5f);",Account[playerid],VBattery[v]);if(!SQL(q)) return Rollback();charge=0.0;
    }else {
        format(q,sizeof q,"SELECT id,charge FROM battery_packs WHERE account_id=%d ORDER BY charge DESC LIMIT 1;",Account[playerid]);new DBResult:r=DB_ExecuteQuery(Database,q);
        if(!r || DB_GetRowCount(r)!=1) {if(r) DB_FreeResultSet(r);return Rollback();}
        new pack=DB_GetFieldInt(r,0);charge=DB_GetFieldFloat(r,1);DB_FreeResultSet(r);
        if(charge<=VBattery[v]) {return Rollback();}
        format(q,sizeof q,"UPDATE battery_packs SET charge=%.5f WHERE id=%d;",VBattery[v],pack);if(!SQL(q)) return Rollback();
    }
    format(q,sizeof q,"UPDATE vehicles SET battery=%.5f WHERE id=%d;",charge,VehicleID[v]);if(!SQL(q) || !CommitPlayer(playerid,"battery_swap")) return Rollback();VRevision[v]++;VBattery[v]=charge;return true;
}
stock ShowBatteries(playerid) {
    new q[180];format(q,sizeof q,"SELECT id,CAST(charge AS INTEGER) FROM battery_packs WHERE account_id=%d ORDER BY id;",Account[playerid]);new DBResult:r=DB_ExecuteQuery(Database,q);if(!r) return 0;
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        new msg[320];format(msg,sizeof msg,"Аккумулятор №%d: %d%%",DB_GetFieldInt(r,0),DB_GetFieldInt(r,1));RussianChat(playerid,COLOR,msg);DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);RussianChat(playerid,COLOR,"В мастерской можно создать или зарядить аккумулятор. Ставь и снимай его у заглушённой машины. Лимит — два.");return 1;
}
