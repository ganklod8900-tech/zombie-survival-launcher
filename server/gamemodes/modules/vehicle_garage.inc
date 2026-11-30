new SaleSeller[MAX_PLAYERS],SaleStable[MAX_PLAYERS],SaleEpoch[MAX_PLAYERS],SalePrice[MAX_PLAYERS],SaleUntil[MAX_PLAYERS],SaleGeneration[MAX_PLAYERS];
stock VehicleOccupied(v) {
    for(new p;p<MAX_PLAYERS;p++) if(IsPlayerConnected(p) && GetPlayerVehicleID(p)==v) return 1;
    return 0;
}
stock ShowGarage(playerid) {
    new q[450];
    format(q,sizeof q,"SELECT id,model,destroyed,COALESCE(parked,0),CAST(odometer AS INTEGER) FROM vehicles LEFT JOIN vehicle_garage ON vehicle_garage.vehicle_id=id LEFT JOIN vehicle_tuning ON vehicle_tuning.vehicle_id=id WHERE owner_id=%d ORDER BY id;",Account[playerid]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r) return 0;
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        new msg[140];
        format(msg,sizeof msg,"Car #%d model %d | wreck %d | stored %d | %d km",DB_GetFieldInt(r,0),DB_GetFieldInt(r,1),DB_GetFieldInt(r,2),DB_GetFieldInt(r,3),DB_GetFieldInt(r,4));
        SendClientMessage(playerid,COLOR,msg);
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    SendClientMessage(playerid,COLOR,"/garage store | /garage get ID | /garage recover ID | /garage locate ID. Max 2 active owned cars.");
    return 1;
}
stock bool:GarageStore(playerid,v,bool:checkPlace=true) {
    if(!CarStopped(v) || VOwner[v]!=Account[playerid] || VehicleOccupied(v) || VehicleInWorkshop(v) || (checkPlace && (NearBase(playerid)==0 || !CarJobNear(playerid,v))) || !BeginPlayer(playerid)) return false;
    if(!SnapshotVehicle(v)) return Rollback();
    new q[250];
    format(q,sizeof q,"UPDATE vehicle_garage SET parked=1 WHERE vehicle_id=%d AND parked=0;",VehicleID[v]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || !CommitPlayer(playerid,"garage_store")) return Rollback();
    DestroyVehicle(v);
    VehicleID[v]=0;
    return true;
}
stock LoadSpawnedCar(v,DBResult:r) {
    VehicleID[v]=DB_GetFieldIntByName(r,"id");
    VOwner[v]=DB_GetFieldIntByName(r,"owner_id");
    VModel[v]=DB_GetFieldIntByName(r,"model");
    VRevision[v]=DB_GetFieldIntByName(r,"revision");
    VFuel[v]=DB_GetFieldFloatByName(r,"fuel");
    VEngine[v]=DB_GetFieldFloatByName(r,"engine");
    VBattery[v]=DB_GetFieldFloatByName(r,"battery");
    VTyres[v]=DB_GetFieldFloatByName(r,"tyres");
    VHealth[v]=DB_GetFieldFloatByName(r,"health");
    VArmour[v]=DB_GetFieldIntByName(r,"armour_level");
    VLocked[v]=true;
    VDead[v]=false;
    AlarmUntil[v]=0;
    SetVehicleHealth(v,VHealth[v]);
    SetVehicleParamsEx(v,0,0,0,1,0,0,0);
    new q[250];
    format(q,sizeof q,"SELECT rack,radiator,muffler FROM vehicle_mods WHERE vehicle_id=%d;",VehicleID[v]);
    new DBResult:m=DB_ExecuteQuery(Database,q);
    for(new k;k<3;k++) VMods[v][k]=m && DB_GetRowCount(m)>0 ? DB_GetFieldInt(m,k):0;
    if(m) DB_FreeResultSet(m);
    if(!LoadCarSecurity(v) || !LoadCarTuning(v)) {
        FailClosed("garage spawn state");
        return 0;
    }
    ApplySavedTuning(v);
    return 1;
}
stock bool:GarageGet(playerid,stable,bool:checkPlace=true) {
    new base=checkPlace ? NearBase(playerid):1;
    if(stable<=0 || !base || DownUntil[playerid] || ActiveOwned(Account[playerid])>=2 || CarByID(stable)!=INVALID_VEHICLE_ID || (checkPlace && GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT)) return false;
    new Float:x=BasePos[base-1][0]+12,Float:y=BasePos[base-1][1]+5,Float:z=BasePos[base-1][2];
    new bool:space=false;
    for(new slot;slot<5;slot++) {
        space=true;
        x=BasePos[base-1][0]+12+float(slot*6);
        for(new v=1;v<MAX_VEHICLES;v++) if(IsValidVehicle(v)) {
            new Float:a,Float:b,Float:c;
            GetVehiclePos(v,a,b,c);
            if((a-x)*(a-x)+(b-y)*(b-y)+(c-z)*(c-z)<25.0) {
                space=false;
                break;
            }
        }
        if(space) break;
    }
    if(!space || !BeginPlayer(playerid)) return false;
    new q[500];
    format(q,sizeof q,"UPDATE vehicle_garage SET parked=0 WHERE vehicle_id=%d AND parked=1 AND EXISTS(SELECT 1 FROM vehicles WHERE id=%d AND owner_id=%d AND destroyed=0);",stable,stable,Account[playerid]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    format(q,sizeof q,"UPDATE vehicles SET x=%.5f,y=%.5f,z=%.5f,locked=1,revision=revision+1 WHERE id=%d;",x,y,z,stable);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"SELECT * FROM vehicles WHERE id=%d;",stable);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || DB_GetRowCount(r)!=1) {
        if(r) DB_FreeResultSet(r);
        return Rollback();
    }
    new v=CreateVehicle(DB_GetFieldIntByName(r,"model"),x,y,z,DB_GetFieldFloatByName(r,"angle"),1,1,-1);
    if(v==INVALID_VEHICLE_ID) {
        DB_FreeResultSet(r);
        return Rollback();
    }
    if(!CommitPlayer(playerid,"garage_get")) {
        DestroyVehicle(v);
        DB_FreeResultSet(r);
        return false;
    }
    LoadSpawnedCar(v,r);
    DB_FreeResultSet(r);
    return Healthy;
}
stock bool:GarageRecover(playerid,stable,bool:checkPlace=true) {
    if(stable<=0 || DownUntil[playerid] || CarByID(stable)!=INVALID_VEHICLE_ID || (checkPlace && (NearBase(playerid)==0 || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT)) || !BeginPlayer(playerid)) return false;
    if(Cash[playerid]<150 || ItemQty(playerid,8)<1 || !Spend(playerid,7,4) || !Spend(playerid,6,4) || !Spend(playerid,4,1)) return Rollback();
    new q[450];
    format(q,sizeof q,"UPDATE vehicles SET destroyed=0,health=700,engine=60,battery=40,fuel=10,tyres=60,locked=1,revision=revision+1 WHERE id=%d AND owner_id=%d AND destroyed=1;",stable,Account[playerid]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    format(q,sizeof q,"UPDATE vehicle_garage SET parked=1 WHERE vehicle_id=%d;",stable);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"UPDATE characters SET cash=cash-150 WHERE account_id=%d;",Account[playerid]);
    if(!SQL(q) || !CommitPlayer(playerid,"recover_wreck")) return Rollback();
    Cash[playerid]-=150;
    if(Spawned[playerid]) GivePlayerMoney(playerid,-150);
    return true;
}
stock GarageLocate(playerid,stable) {
    new q[300];
    format(q,sizeof q,"SELECT x,y,z,destroyed,parked FROM vehicles JOIN vehicle_garage ON vehicle_id=id WHERE id=%d AND owner_id=%d;",stable,Account[playerid]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || !DB_GetRowCount(r)) {
        if(r) DB_FreeResultSet(r);
        return 0;
    }
    new v=CarByID(stable),Float:x=DB_GetFieldFloat(r,0),Float:y=DB_GetFieldFloat(r,1),Float:z=DB_GetFieldFloat(r,2);
    if(v!=INVALID_VEHICLE_ID) GetVehiclePos(v,x,y,z);
    new msg[140];
    format(msg,sizeof msg,"Car #%d at %.0f %.0f %.1f | wreck %d | stored %d",stable,x,y,z,DB_GetFieldInt(r,3),DB_GetFieldInt(r,4));
    SendClientMessage(playerid,COLOR,msg);
    SetPlayerMapIcon(playerid,30,x,y,z,55,COLOR,MAPICON_GLOBAL);
    DB_FreeResultSet(r);
    return 1;
}
stock bool:OfferCar(playerid,v,peer,price) {
    if(peer<0 || peer>=MAX_PLAYERS || peer==playerid || !Auth[peer] || !TeamNear(playerid,peer) || !CarJobNear(playerid,v) || VOwner[v]!=Account[playerid] || VehicleOccupied(v) || VehicleInWorkshop(v) || price<0 || price>1000000) return false;
    SaleSeller[peer]=Account[playerid];
    SaleStable[peer]=VehicleID[v];
    SaleEpoch[peer]=VKeyEpoch[v];
    SalePrice[peer]=price;
    SaleUntil[peer]=gettime()+60;
    SaleGeneration[peer]=Generation[playerid];
    new msg[140];
    format(msg,sizeof msg,"Car #%d offered for $%d by account #%d. /acceptcar within 60s beside the seller and car.",VehicleID[v],price,Account[playerid]);
    SendClientMessage(peer,COLOR,msg);
    return true;
}
stock bool:AcceptCar(playerid,bool:checkPlace=true) {
    if(!SaleStable[playerid] || SaleUntil[playerid]<=gettime() || DownUntil[playerid] || ActiveOwned(Account[playerid])>=2) return false;
    new seller=INVALID_PLAYER_ID;
    for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && Account[p]==SaleSeller[playerid] && p!=playerid) {
        seller=p;
        break;
    }
    new v=CarByID(SaleStable[playerid]),price=SalePrice[playerid];
    if(seller==INVALID_PLAYER_ID || v==INVALID_VEHICLE_ID || VOwner[v]!=Account[seller] || VKeyEpoch[v]!=SaleEpoch[playerid] || VehicleInWorkshop(v) || VehicleOccupied(v) || (checkPlace && (Generation[seller]!=SaleGeneration[playerid] || !TeamNear(playerid,seller) || !CarJobNear(playerid,v))) || Cash[playerid]<price || !BeginPlayer(playerid)) return false;
    if(!Snapshot(seller) || !SnapshotVehicle(v)) return Rollback();
    new q[400];
    format(q,sizeof q,"UPDATE vehicles SET owner_id=%d,locked=1 WHERE id=%d AND owner_id=%d;",Account[playerid],VehicleID[v],Account[seller]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    format(q,sizeof q,"UPDATE characters SET cash=cash-%d WHERE account_id=%d;",price,Account[playerid]);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"UPDATE characters SET cash=cash+%d WHERE account_id=%d;",price,Account[seller]);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"UPDATE vehicle_security SET epoch=epoch+1,broken=0,rebuilt=1 WHERE vehicle_id=%d;",VehicleID[v]);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"DELETE FROM vehicle_keys WHERE vehicle_id=%d;",VehicleID[v]);
    if(!SQL(q)) return Rollback();
    format(q,sizeof q,"INSERT INTO vehicle_keys VALUES(%d,%d,%d);",VehicleID[v],Account[playerid],VKeyEpoch[v]+1);
    if(!SQL(q) || !CommitPlayer(playerid,"car_sale")) return Rollback();
    Revision[seller]++;
    VRevision[v]++;
    VKeyEpoch[v]++;
    VOwner[v]=Account[playerid];
    VLocked[v]=true;
    Cash[playerid]-=price;
    Cash[seller]+=price;
    SaleStable[playerid]=0;
    if(Spawned[playerid]) GivePlayerMoney(playerid,-price);
    if(Spawned[seller]) GivePlayerMoney(seller,price);
    new e,l,a,d,b,t,o;
    GetVehicleParamsEx(v,e,l,a,d,b,t,o);
    SetVehicleParamsEx(v,0,l,a,1,b,t,o);
    return true;
}
stock SeedTunableCars() {
    if(Scalar("SELECT CAST(value AS INTEGER) FROM world_state WHERE key='vehicle_lots_v6';")==1) return 1;
    if(!SQL("BEGIN IMMEDIATE;")) return 0;
    new models[9]={
        560,562,565,567,575,536,534,559,561
    }
    ,q[350];
    for(new i;i<9;i++) {
        new b=i/3;
        format(q,sizeof q,"INSERT INTO vehicles(model,x,y,z,angle,locked) VALUES(%d,%.5f,%.5f,%.5f,180,1);",models[i],BasePos[b][0]+45.0+float((i%3)*7),BasePos[b][1]+10.0,BasePos[b][2]);
        if(!SQL(q)) {
            Rollback();
            return 0;
        }
    }
    if(!SQL("UPDATE world_state SET value='1' WHERE key='vehicle_lots_v6';") || !SQL("COMMIT;")) {
        Rollback();
        return 0;
    }
    return 1;
}
