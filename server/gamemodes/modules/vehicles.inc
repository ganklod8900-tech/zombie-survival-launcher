new RepairTarget[MAX_PLAYERS],RepairStable[MAX_PLAYERS],RepairStarted[MAX_PLAYERS],RepairDuration[MAX_PLAYERS];
new VehicleID[MAX_VEHICLES],VOwner[MAX_VEHICLES],VModel[MAX_VEHICLES],VRevision[MAX_VEHICLES];
new bool:VLocked[MAX_VEHICLES],bool:VDead[MAX_VEHICLES];
new Float:VFuel[MAX_VEHICLES],Float:VEngine[MAX_VEHICLES],Float:VBattery[MAX_VEHICLES],Float:VTyres[MAX_VEHICLES],Float:VHealth[MAX_VEHICLES];
new VArmour[MAX_VEHICLES];
stock Capacity(model) {
    switch(model) { case 401,410,436,496,546,589:return 15; case 422,478,543,554,600,605:return 40; case 400,489,500,579:return 30; case 403,414,443,455,456,498,499,514,515,524,578:return 80; case 413,418,440,459,482,483,508:return 45; }
    return 20;
}
stock LoadVehicles() {
    if(Scalar("SELECT count(*) FROM vehicles;")==0) {
        for(new i;i<10;i++) {
            new models[]={401,422,400,413,508,403,482,489,543,418}; new q[256];
            format(q,sizeof q,"INSERT INTO vehicles(model,x,y,z,angle) VALUES(%d,%.2f,-1654,13.5,180);",models[i],2430.0+i*7.0); SQL(q);
        }
    }
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT * FROM vehicles WHERE destroyed=0 ORDER BY id LIMIT 128;");
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        new model=DB_GetFieldIntByName(r,"model");
        new v=CreateVehicle(model,DB_GetFieldFloatByName(r,"x"),DB_GetFieldFloatByName(r,"y"),DB_GetFieldFloatByName(r,"z"),DB_GetFieldFloatByName(r,"angle"),-1,-1,-1);
        if(v!=INVALID_VEHICLE_ID) {
            VehicleID[v]=DB_GetFieldIntByName(r,"id"); VOwner[v]=DB_GetFieldIntByName(r,"owner_id"); VModel[v]=model; VRevision[v]=DB_GetFieldIntByName(r,"revision");
            VFuel[v]=DB_GetFieldFloatByName(r,"fuel"); VEngine[v]=DB_GetFieldFloatByName(r,"engine"); VBattery[v]=DB_GetFieldFloatByName(r,"battery"); VTyres[v]=DB_GetFieldFloatByName(r,"tyres"); VHealth[v]=DB_GetFieldFloatByName(r,"health"); VLocked[v]=DB_GetFieldIntByName(r,"locked")!=0; VArmour[v]=DB_GetFieldIntByName(r,"armour_level");
            SetVehicleHealth(v,VHealth[v]); SetVehicleParamsEx(v,0,0,0,VLocked[v],0,0,0);
        }
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
}
stock bool:SnapshotVehicle(v) {
    new Float:x,Float:y,Float:z,Float:a;
    if(!VDead[v]) { GetVehiclePos(v,x,y,z); GetVehicleZAngle(v,a); GetVehicleHealth(v,VHealth[v]); }
    else { new q0[128]; format(q0,sizeof q0,"SELECT x,y,z,angle FROM vehicles WHERE id=%d;",VehicleID[v]); new DBResult:r=DB_ExecuteQuery(Database,q0); x=DB_GetFieldFloat(r,0); y=DB_GetFieldFloat(r,1); z=DB_GetFieldFloat(r,2); a=DB_GetFieldFloat(r,3); DB_FreeResultSet(r); }
    new q[1200];
    format(q,sizeof q,"UPDATE vehicles SET x=%.5f,y=%.5f,z=%.5f,angle=%.4f,health=%.3f,fuel=%.5f,engine=%.5f,battery=%.5f,tyres=%.5f,armour_level=%d,locked=%d,destroyed=%d,revision=revision+1,updated_at=CAST((julianday('now')-2440587.5)*86400 AS INTEGER) WHERE id=%d AND revision=%d;",x,y,z,a,VHealth[v],VFuel[v],VEngine[v],VBattery[v],VTyres[v],VArmour[v],_:VLocked[v],_:VDead[v],VehicleID[v],VRevision[v]);
    if(!SQL(q)) return false;
    if(Scalar("SELECT changes();")!=1) { FailClosed("Vehicle revision conflict"); return false; }
    return true;
}
stock bool:SaveVehicle(v) {
    if(!Healthy || !SQL("BEGIN IMMEDIATE;")) return false;
    if(!SnapshotVehicle(v) || !SQL("COMMIT;")) return Rollback();
    VRevision[v]++; return true;
}
stock NearestVehicle(playerid) {
    if(GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0) return INVALID_VEHICLE_ID;
    for(new v=1;v<MAX_VEHICLES;v++) if(VehicleID[v] && !VDead[v]) {
        new Float:x,Float:y,Float:z; GetVehiclePos(v,x,y,z);
        if(IsPlayerInRangeOfPoint(playerid,5.0,x,y,z)) return v;
    }
    return INVALID_VEHICLE_ID;
}
stock bool:Transfer(playerid,bool:vehicle,target,item,count,bool:take) {
    if(item<0 || item>=ITEMS || count<1 || count>80) return false;
    if(vehicle && (target<=0 || target>=MAX_VEHICLES || !VehicleID[target] || VDead[target] || (VLocked[target] && VOwner[target]!=Account[playerid]))) return false;
    if(!BeginPlayer(playerid)) return false;
    new table[20],column[20],id,capacity;
    if(vehicle) { table="vehicle_cargo"; column="vehicle_id"; id=VehicleID[target]; capacity=Capacity(VModel[target]); }
    else { table="base_cargo"; column="base_id"; id=target; capacity=500; }
    new q[400]; format(q,sizeof q,"SELECT COALESCE(sum(qty),0) FROM %s WHERE %s=%d;",table,column,id);
    new stored=Scalar(q);
    format(q,sizeof q,"INSERT OR IGNORE INTO %s(%s,item,qty) VALUES(%d,%d,0);",table,column,id,item);
    if(!SQL(q)) return Rollback();
    if(take) {
        if(BagSize(playerid)+count>20) return Rollback();
        format(q,sizeof q,"UPDATE %s SET qty=qty-%d WHERE %s=%d AND item=%d AND qty>=%d;",table,count,column,id,item,count);
        if(!SQL(q) || Scalar("SELECT changes();")!=1 || !Grant(playerid,item,count)) return Rollback();
    } else {
        if(stored+count>capacity || !Spend(playerid,item,count)) return Rollback();
        format(q,sizeof q,"UPDATE %s SET qty=qty+%d WHERE %s=%d AND item=%d;",table,count,column,id,item);
        if(!SQL(q)) return Rollback();
    }
    new details[128];format(details,sizeof details,"container=%s;id=%d;item=%d;qty=%d;take=%d",table,id,item,count,_:take);
    return CommitPlayer(playerid,"transfer",details);
}
stock bool:VehicleAction(playerid,v,const action[]) {
    if(v==INVALID_VEHICLE_ID || !VehicleID[v] || VDead[v]) return false;
    if(VLocked[v] && VOwner[v]!=Account[playerid]) return false;
    new Float:vx,Float:vy,Float:vz; GetVehicleVelocity(v,vx,vy,vz);
    if(vx*vx+vy*vy+vz*vz>0.04) return false;
    if(!BeginPlayer(playerid)) return false;
    if(!SnapshotVehicle(v)) return Rollback();
    new q[400],kind;
    if(!strcmp(action,"claim",true)) {
        if(VOwner[v] || Cash[playerid]<200) return Rollback();
        format(q,sizeof q,"UPDATE vehicles SET owner_id=%d WHERE id=%d AND owner_id IS NULL;",Account[playerid],VehicleID[v]);
        if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
        format(q,sizeof q,"UPDATE characters SET cash=cash-200 WHERE account_id=%d AND cash>=200;",Account[playerid]);
        if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback(); kind=1;
    } else if(!strcmp(action,"refuel",true)) {
        if(VFuel[v]>=100.0 || !Spend(playerid,4,1)) return Rollback();
        format(q,sizeof q,"UPDATE vehicles SET fuel=MIN(100,fuel+25) WHERE id=%d;",VehicleID[v]);
        if(!SQL(q)) return Rollback(); kind=2;
    } else if(!strcmp(action,"repair",true)) {
        if(ItemQty(playerid,8)<1 || !Spend(playerid,7,2) || !Spend(playerid,6,1)) return Rollback();
        format(q,sizeof q,"UPDATE vehicles SET health=1000,engine=100,battery=100,tyres=100 WHERE id=%d;",VehicleID[v]); if(!SQL(q)) return Rollback(); kind=3;
    } else if(!strcmp(action,"lock",true)) {
        if(VOwner[v]!=Account[playerid]) return Rollback();
        format(q,sizeof q,"UPDATE vehicles SET locked=%d WHERE id=%d;",!VLocked[v],VehicleID[v]); if(!SQL(q)) return Rollback(); kind=4;
    } else return Rollback();
    if(kind==3 && !StageXP(playerid,1,15)) return Rollback();
    if(!CommitPlayer(playerid,"vehicle_action")) return false;
    VRevision[v]++;
    if(kind==1) { VOwner[v]=Account[playerid]; Cash[playerid]-=200; GivePlayerMoney(playerid,-200); }
    if(kind==2) { VFuel[v]+=25.0; if(VFuel[v]>100.0) VFuel[v]=100.0; }
    if(kind==3) { AcceptXP(playerid,1,15); VHealth[v]=1000.0; VEngine[v]=100.0; VBattery[v]=100.0; VTyres[v]=100.0; RepairVehicle(v); SetVehicleHealth(v,1000.0); }
    if(kind==4) { VLocked[v]=!VLocked[v]; SetVehicleParamsEx(v,0,0,0,VLocked[v],0,0,0); }
    return true;
}

stock RepairTime(playerid) { new duration=6000-480*SkillLevel(playerid,1);return Role[playerid]==2 ? duration*3/4:duration; }
stock bool:PrepareRepair(playerid,v) {
    if(RepairTarget[playerid] || v==INVALID_VEHICLE_ID || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT || VDead[v]) return false;
    if(ItemQty(playerid,8)<1 || ItemQty(playerid,7)<2 || ItemQty(playerid,6)<1 || (VLocked[v] && VOwner[v]!=Account[playerid])) return false;
    RepairTarget[playerid]=v; RepairStable[playerid]=VehicleID[v]; RepairStarted[playerid]=GetTickCount(); RepairDuration[playerid]=RepairTime(playerid);
    SendClientMessage(playerid,COLOR,"Repair started. Stay on foot within 5m; damage or entering a vehicle cancels. Materials are spent only on success."); return true;
}
stock TickRepair(playerid) {
    new v=RepairTarget[playerid];if(!v) return 0;
    new Float:x,Float:y,Float:z;
    if(VehicleID[v]!=RepairStable[playerid] || VDead[v] || !IsValidVehicle(v) || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT) { RepairTarget[playerid]=0; return 0; }
    GetVehiclePos(v,x,y,z);
    if(!IsPlayerInRangeOfPoint(playerid,5.0,x,y,z)) { RepairTarget[playerid]=0; return 0; }
    if(GetTickCount()-RepairStarted[playerid]>=RepairDuration[playerid]) {
        RepairTarget[playerid]=0;
        SendClientMessage(playerid,COLOR,VehicleAction(playerid,v,"repair") ? "Repair completed and saved.":"Repair cancelled: access/resources/movement changed.");
    }
    return 1;
}
