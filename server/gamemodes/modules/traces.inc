#define TRACE_OBJECTS 64
new TraceObjects[TRACE_OBJECTS],Text3D:TraceLabels[TRACE_OBJECTS];
new bool:TracesDirty;
stock StageTrace(playerid,kind,code,Float:x,Float:y,Float:z,ttl) {
    new q[450];format(q,sizeof q,"INSERT INTO world_traces(kind,owner_id,x,y,z,code,expires) VALUES(%d,%d,%.5f,%.5f,%.5f,%d,%d);",kind,Account[playerid],x,y,z,code,gettime()+ttl);if(!SQL(q)) return 0;return Scalar("SELECT last_insert_rowid();");
}
stock bool:StageBag(playerid,Float:x,Float:y,Float:z) {
    new id=StageTrace(playerid,0,0,x,y,z,604800);if(id<=0) return false;new q[400];
    format(q,sizeof q,"INSERT INTO trace_items SELECT %d,item,qty FROM inventory WHERE account_id=%d AND qty>0;",id,Account[playerid]);if(!SQL(q)) return false;
    format(q,sizeof q,"INSERT INTO trace_batteries(trace_id,charge) SELECT %d,charge FROM battery_packs WHERE account_id=%d;",id,Account[playerid]);if(!SQL(q)) return false;
    format(q,sizeof q,"INSERT INTO trace_lockpicks SELECT %d,qty FROM lockpick_tools WHERE account_id=%d AND qty>0;",id,Account[playerid]);if(!SQL(q)) return false;
    format(q,sizeof q,"INSERT INTO trace_vehicle_spares SELECT %d,qty FROM vehicle_spares WHERE account_id=%d AND qty>0;",id,Account[playerid]);if(!SQL(q)) return false;
    format(q,sizeof q,"DELETE FROM vehicle_spares WHERE account_id=%d;",Account[playerid]);if(!SQL(q)) return false;
    format(q,sizeof q,"DELETE FROM lockpick_tools WHERE account_id=%d;",Account[playerid]);if(!SQL(q)) return false;
    format(q,sizeof q,"DELETE FROM battery_packs WHERE account_id=%d;",Account[playerid]);if(!SQL(q)) return false;
    format(q,sizeof q,"DELETE FROM inventory WHERE account_id=%d;",Account[playerid]);return SQL(q);
}
stock bool:DropBag(playerid,bool:checkPlace=true) {
    if(DownUntil[playerid] || (checkPlace && (GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0 || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT)) || BagSize(playerid)<1 || !BeginPlayer(playerid)) return false;
    if(!StageBag(playerid,PX[playerid],PY[playerid],PZ[playerid]) || !CommitPlayer(playerid,"drop_bag")) return Rollback();TracesDirty=true;return true;
}
stock bool:LeaveNote(playerid,code) {
    if(code<0 || code>2 || DownUntil[playerid] || GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0 || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT || !BeginPlayer(playerid)) return false;
    if(!Spend(playerid,9,1) || StageTrace(playerid,1,code,PX[playerid],PY[playerid],PZ[playerid],604800)<=0 || !CommitPlayer(playerid,"leave_note")) return Rollback();TracesDirty=true;return true;
}
stock bool:TakeTrace(playerid,id,bool:checkPlace=true) {
    if(id<=0 || DownUntil[playerid] || !BeginPlayer(playerid)) return false;new q[500];format(q,sizeof q,"SELECT x,y,z FROM world_traces WHERE id=%d AND kind=0 AND claimed_by IS NULL AND expires>%d;",id,gettime());new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || DB_GetRowCount(r)!=1) {if(r) DB_FreeResultSet(r);return Rollback();}
    new Float:x=DB_GetFieldFloat(r,0),Float:y=DB_GetFieldFloat(r,1),Float:z=DB_GetFieldFloat(r,2);DB_FreeResultSet(r);
    if(checkPlace && (GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0 || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT || !IsPlayerInRangeOfPoint(playerid,6.0,x,y,z))) return Rollback();
    format(q,sizeof q,"SELECT count(*) FROM trace_batteries WHERE trace_id=%d;",id);new packs=Scalar(q);if(BatteryCount(playerid)+packs>2 || BagSize(playerid)+packs>20) return Rollback();
    format(q,sizeof q,"INSERT INTO battery_packs(account_id,charge) SELECT %d,charge FROM trace_batteries WHERE trace_id=%d;",Account[playerid],id);if(!SQL(q)) return Rollback();
    format(q,sizeof q,"SELECT qty FROM trace_lockpicks WHERE trace_id=%d;",id);new picks=Scalar(q);if(LockpickCount(playerid)+picks>5 || BagSize(playerid)+picks>20) return Rollback();
    if(picks>0) {format(q,sizeof q,"INSERT INTO lockpick_tools VALUES(%d,%d) ON CONFLICT(account_id) DO UPDATE SET qty=qty+%d;",Account[playerid],picks,picks);if(!SQL(q)) return Rollback();}
    format(q,sizeof q,"SELECT qty FROM trace_vehicle_spares WHERE trace_id=%d;",id);
    new spares=Scalar(q);
    if(spares>0) {
        if(FieldSpareCount(playerid)+spares>3 || BagSize(playerid)+spares>20) return Rollback();
        format(q,sizeof q,"INSERT INTO vehicle_spares VALUES(%d,%d) ON CONFLICT(account_id) DO UPDATE SET qty=qty+excluded.qty;",Account[playerid],spares);
        if(!SQL(q)) return Rollback();
    }
    format(q,sizeof q,"SELECT item,qty FROM trace_items WHERE trace_id=%d;",id);r=DB_ExecuteQuery(Database,q);if(!r) return Rollback();new bool:ok=true;
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        if(!Grant(playerid,DB_GetFieldInt(r,0),DB_GetFieldInt(r,1))) {ok=false;break;}
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);if(!ok) return Rollback();
    format(q,sizeof q,"UPDATE world_traces SET claimed_by=%d WHERE id=%d AND claimed_by IS NULL;",Account[playerid],id);if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    new details[64];format(details,sizeof details,"trace=%d",id);if(!CommitPlayer(playerid,"take_bag",details)) return Rollback();TracesDirty=true;return true;
}
stock bool:StageDeathTrace(playerid,Float:x,Float:y,Float:z) {
    if(StageTrace(playerid,2,0,x,y,z,2592000)<=0) return false;
    if(DeathBag && BagSize(playerid)>0 && !StageBag(playerid,x,y,z)) return false;TracesDirty=true;return true;
}
stock bool:StageLootTrace(playerid,site) {
    new q[200];format(q,sizeof q,"DELETE FROM world_traces WHERE kind=3 AND code=%d;",site);if(!SQL(q)) return false;
    return StageTrace(playerid,3,site,Sites[site][0],Sites[site][1],Sites[site][2],LootSeconds)>0;
}
stock bool:RefreshTraces(bool:first=false) {
    if(first) for(new i;i<TRACE_OBJECTS;i++) {TraceObjects[i]=INVALID_OBJECT_ID;TraceLabels[i]=Text3D:INVALID_3DTEXT_ID;}
    for(new i;i<TRACE_OBJECTS;i++) {if(TraceObjects[i]!=INVALID_OBJECT_ID) DestroyObject(TraceObjects[i]);if(TraceLabels[i]!=Text3D:INVALID_3DTEXT_ID) Delete3DTextLabel(TraceLabels[i]);TraceObjects[i]=INVALID_OBJECT_ID;TraceLabels[i]=Text3D:INVALID_3DTEXT_ID;}
    new q[250];format(q,sizeof q,"SELECT id,kind,x,y,z,code,owner_id FROM world_traces WHERE claimed_by IS NULL AND expires>%d ORDER BY id DESC LIMIT 64;",gettime());new DBResult:r=DB_ExecuteQuery(Database,q);if(!r) return false;
    new names[4][]={"BACKPACK","NOTE","MEMORIAL","SCAVENGED"},notes[3][]={"Danger ahead","Supplies nearby","Evacuation route"};
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        new kind=DB_GetFieldInt(r,1),Float:x=DB_GetFieldFloat(r,2),Float:y=DB_GetFieldFloat(r,3),Float:z=DB_GetFieldFloat(r,4),label[320];
        format(label,sizeof label,"%s №%d · аккаунт №%d",names[kind],DB_GetFieldInt(r,0),DB_GetFieldInt(r,6));
        if(kind==1) format(label,sizeof label,"NOTE #%d: %s | account #%d",DB_GetFieldInt(r,0),notes[DB_GetFieldInt(r,5)%3],DB_GetFieldInt(r,6));
        TraceObjects[i]=CreateObject(kind==0 ? 371:kind==2 ? 1254:1271,x,y,z-0.5,0,0,0);TraceLabels[i]=RussianLabel(label,COLOR,x,y,z+1.0,25.0,0);DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);TracesDirty=false;return true;
}
stock TickTraces(seconds) {
    if(seconds%60==0) {new q[160];format(q,sizeof q,"DELETE FROM world_traces WHERE expires<=%d;",gettime());if(!SQL(q)) return 0;TracesDirty=true;}
    if(TracesDirty) RefreshTraces();return 1;
}
stock ShowTraces(playerid) {
    Capture(playerid);new q[500];format(q,sizeof q,"SELECT id,kind,owner_id,code FROM world_traces WHERE claimed_by IS NULL AND expires>%d AND (x-(%.5f))*(x-(%.5f))+(y-(%.5f))*(y-(%.5f))+(z-(%.5f))*(z-(%.5f))<3600 ORDER BY (kind=0) DESC,id DESC LIMIT 8;",gettime(),PX[playerid],PX[playerid],PY[playerid],PY[playerid],PZ[playerid],PZ[playerid]);new DBResult:r=DB_ExecuteQuery(Database,q);if(!r) return 0;
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        new msg[320];format(msg,sizeof msg,"След №%d · тип %d · хозяин №%d · код %d",DB_GetFieldInt(r,0),DB_GetFieldInt(r,1),DB_GetFieldInt(r,2),DB_GetFieldInt(r,3));RussianChat(playerid,COLOR,msg);DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);return 1;
}
