// Host-owned settings, persisted in SQLite. Changes require a clean restart.
new Difficulty=1,ZombieLimit=40,LootSeconds=1800,FriendlyFire,DeathCash=10,DeathBag,EventSeconds=1200;
new Role[MAX_PLAYERS],RoleAfter[MAX_PLAYERS],DownUntil[MAX_PLAYERS];
new bool:GridOff;
stock bool:LoadWorldRules() {
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT * FROM world_rules WHERE id=1;");
    if(!r || DB_GetRowCount(r)!=1) { if(r) DB_FreeResultSet(r); FailClosed("world rules"); return false; }
    Difficulty=DB_GetFieldIntByName(r,"difficulty"); ZombieLimit=DB_GetFieldIntByName(r,"zombies"); LootSeconds=DB_GetFieldIntByName(r,"loot_seconds");
    FriendlyFire=DB_GetFieldIntByName(r,"friendly_fire"); DeathCash=DB_GetFieldIntByName(r,"death_cash"); DeathBag=DB_GetFieldIntByName(r,"death_bag"); EventSeconds=DB_GetFieldIntByName(r,"event_seconds"); DB_FreeResultSet(r);
    SetServerRule("coop_difficulty","%d",Difficulty); SetServerRule("coop_friendly_fire","%d",FriendlyFire); return true;
}
stock ShowWorldRules(playerid) {
    new msg[144];format(msg,sizeof msg,"Difficulty %d | zombies %d/40 | loot %ds | friendly fire %d | death cash -%d%% | lose bag %d",Difficulty,ZombieLimit,LootSeconds,FriendlyFire,DeathCash,DeathBag);SendClientMessage(playerid,COLOR,msg);
}
stock bool:LoadCoopState(playerid) {
    new q[200];format(q,sizeof q,"INSERT OR IGNORE INTO character_coop(account_id) VALUES(%d);",Account[playerid]);if(!SQL(q)) return false;
    format(q,sizeof q,"SELECT role,role_after,down_until FROM character_coop WHERE account_id=%d;",Account[playerid]);new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || DB_GetRowCount(r)!=1) {if(r) DB_FreeResultSet(r);return false;}
    Role[playerid]=DB_GetFieldInt(r,0);RoleAfter[playerid]=DB_GetFieldInt(r,1);DownUntil[playerid]=DB_GetFieldInt(r,2);DB_FreeResultSet(r);return true;
}
stock bool:StageCoopState(playerid) {
    new q[256];format(q,sizeof q,"INSERT OR REPLACE INTO character_coop(account_id,role,role_after,down_until) VALUES(%d,%d,%d,%d);",Account[playerid],Role[playerid],RoleAfter[playerid],DownUntil[playerid]);return SQL(q);
}
stock bool:SelectRole(playerid,role,bool:checkPlace=true) {
    if(role<0 || role>3 || DownUntil[playerid] || Role[playerid]==role || RoleAfter[playerid]>gettime() || (checkPlace && (NearBase(playerid)==0 || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT)) || !BeginPlayer(playerid)) return false;
    new q[240];format(q,sizeof q,"UPDATE character_coop SET role=%d,role_after=%d WHERE account_id=%d;",role,gettime()+600,Account[playerid]);
    if(!SQL(q) || !CommitPlayer(playerid,"role_change")) return Rollback();Role[playerid]=role;RoleAfter[playerid]=gettime()+600;return true;
}
stock ShowRole(playerid) {
    new names[4][]={"survivor","medic","mechanic","scout"},msg[144];format(msg,sizeof msg,"Role: %s. /role medic|mechanic|scout|survivor at a shelter. Changes: once per 10 minutes.",names[Role[playerid]]);SendClientMessage(playerid,COLOR,msg);
}
