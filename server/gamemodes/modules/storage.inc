stock FailClosed(const context[]) {
    SetServerRule("coop_state", "storage_error");
    Healthy=false; printf("ZS STORAGE FAILURE: %s. Gameplay stopped; do not delete the database.",context);
    for(new p;p<MAX_PLAYERS;p++) if(IsPlayerConnected(p) && !IsPlayerNPC(p)) { TogglePlayerControllable(p,false); RussianChat(p,BAD,"Ошибка сохранения. Игра приостановлена. Сообщи хозяину сервера."); }
}
stock bool:SQL(const query[]) {
    new DBResult:r=DB_ExecuteQuery(Database,query);
    if(!r) { FailClosed("SQL execution"); return false; }
    DB_FreeResultSet(r); return true;
}
stock Scalar(const query[]) {
    new DBResult:r=DB_ExecuteQuery(Database,query);
    if(!r) { FailClosed("SQL read"); return -1; }
    new value=DB_GetRowCount(r)>0 ? DB_GetFieldInt(r):0; DB_FreeResultSet(r); return value;
}
stock bool:Rollback() { new DBResult:r=DB_ExecuteQuery(Database,"ROLLBACK;"); if(r) DB_FreeResultSet(r); return false; }
stock bool:Capture(playerid) {
    if(CaptureWorkshopPosition(playerid)) return true;
    if(Spawned[playerid] && IsPlayerConnected(playerid)) {
        new Float:x,Float:y,Float:z;
        new bool:valid=GetPlayerPos(playerid,x,y,z);
        if(valid && x>=-3000.0 && x<=3000.0 && y>=-3000.0 && y<=3000.0 && z>=-100.0 && z<=2000.0) { PX[playerid]=x; PY[playerid]=y; PZ[playerid]=z; }
        GetPlayerFacingAngle(playerid,PA[playerid]);
    }
    return true;
}
stock bool:Snapshot(playerid) {
    Capture(playerid);
    new q[1800];
    format(q,sizeof q,"UPDATE characters SET x=%.5f,y=%.5f,z=%.5f,angle=%.4f,health=%.3f,armour=%.3f,hunger=%.5f,thirst=%.5f,infection=%.5f,cash=%d,survival=%d,mechanics=%d,medicine=%d,interior=%d,world=%d,revision=revision+1,updated_at=CAST((julianday('now')-2440587.5)*86400 AS INTEGER) WHERE account_id=%d AND revision=%d;",PX[playerid],PY[playerid],PZ[playerid],PA[playerid],HP[playerid],Armour[playerid],Hunger[playerid],Thirst[playerid],Infection[playerid],Cash[playerid],XP[playerid][0],XP[playerid][1],XP[playerid][2],Inside[playerid],World[playerid],Account[playerid],Revision[playerid]);
    if(!SQL(q)) return false;
    if(Scalar("SELECT changes();")!=1) { FailClosed("Character revision conflict"); return false; }
    format(q,sizeof q,"INSERT OR REPLACE INTO character_wounds(account_id,bleeding,fracture) VALUES(%d,%d,%d);",Account[playerid],_:Bleeding[playerid],_:Fracture[playerid]);
    if(!SQL(q)) return false;
    if(Spawned[playerid] && IsPlayerConnected(playerid)) {
        new WEAPON:w,ammo;
        for(new slot;slot<13;slot++) {
            if(GetTickCount()<WeaponPendingUntil[playerid][slot]) continue;
            GetPlayerWeaponData(playerid,WEAPON_SLOT:slot,w,ammo);
            // Firearm ammo is debited only by accepted shot callbacks, never twice
            // by a delayed client report in a checkpoint.
            if(w>=WEAPON_COLT45 && w<=WEAPON_SNIPER) continue;
            if(ammo<0) ammo=0;
            // Client reports may lower ammo but can never invent weapons or rounds.
            format(q,sizeof q,"UPDATE weapons SET ammo=MIN(ammo,%d) WHERE account_id=%d AND slot=%d AND weapon=%d;",ammo,Account[playerid],slot,_:w);
            if(!SQL(q)) return false;
        }
    }
    return StageCoopState(playerid) && NightCheckpoint(playerid);
}
stock bool:BeginPlayer(playerid) {
    if(!Healthy || !Auth[playerid] || !SQL("BEGIN IMMEDIATE;")) return false;
    if(!Snapshot(playerid)) return Rollback();
    return true;
}
stock bool:CommitPlayer(playerid,const action[],const details[]="") {
    new q[512]; format(q,sizeof q,"INSERT INTO events(account_id,action,payload) VALUES(%d,'%s','%s');",Account[playerid],action,details);
    if(!SQL(q) || !SQL("COMMIT;")) return Rollback();
    Revision[playerid]++; return true;
}
stock bool:SavePlayer(playerid) { if(!BeginPlayer(playerid)) return false; return CommitPlayer(playerid,"checkpoint"); }
stock ItemQty(playerid,item) {
    new q[160]; format(q,sizeof q,"SELECT qty FROM inventory WHERE account_id=%d AND item=%d;",Account[playerid],item); return Scalar(q);
}
stock BagSize(playerid) {
    new q[350]; format(q,sizeof q,"SELECT COALESCE(sum(qty),0)+(SELECT count(*) FROM battery_packs WHERE account_id=%d)+COALESCE((SELECT qty FROM lockpick_tools WHERE account_id=%d),0) FROM inventory WHERE account_id=%d;",Account[playerid],Account[playerid],Account[playerid]); return Scalar(q)+FieldSpareCount(playerid);
}
stock bool:Spend(playerid,item,amount) {
    if(item<0 || item>=ITEMS || amount<1 || amount>2000) return false;
    new q[200]; format(q,sizeof q,"UPDATE inventory SET qty=qty-%d WHERE account_id=%d AND item=%d AND qty>=%d;",amount,Account[playerid],item,amount);
    return SQL(q) && Scalar("SELECT changes();")==1;
}
stock bool:Grant(playerid,item,amount) {
    if(item<0 || item>=ITEMS || amount<1 || amount>20) return false;
    if(BagSize(playerid)+amount>20) return false;
    new q[256]; format(q,sizeof q,"INSERT OR IGNORE INTO inventory(account_id,item,qty) VALUES(%d,%d,0);",Account[playerid],item);
    if(!SQL(q)) return false;
    format(q,sizeof q,"UPDATE inventory SET qty=qty+%d WHERE account_id=%d AND item=%d;",amount,Account[playerid],item);
    return SQL(q);
}
stock bool:LoadCharacter(playerid) {
    new q[128]; format(q,sizeof q,"SELECT * FROM characters WHERE account_id=%d;",Account[playerid]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || DB_GetRowCount(r)!=1) { if(r) DB_FreeResultSet(r); return false; }
    PX[playerid]=DB_GetFieldFloatByName(r,"x"); PY[playerid]=DB_GetFieldFloatByName(r,"y"); PZ[playerid]=DB_GetFieldFloatByName(r,"z"); PA[playerid]=DB_GetFieldFloatByName(r,"angle");
    HP[playerid]=DB_GetFieldFloatByName(r,"health"); Armour[playerid]=DB_GetFieldFloatByName(r,"armour"); Hunger[playerid]=DB_GetFieldFloatByName(r,"hunger"); Thirst[playerid]=DB_GetFieldFloatByName(r,"thirst"); Infection[playerid]=DB_GetFieldFloatByName(r,"infection");
    Cash[playerid]=DB_GetFieldIntByName(r,"cash"); Revision[playerid]=DB_GetFieldIntByName(r,"revision");
    XP[playerid][0]=DB_GetFieldIntByName(r,"survival"); XP[playerid][1]=DB_GetFieldIntByName(r,"mechanics"); XP[playerid][2]=DB_GetFieldIntByName(r,"medicine"); Inside[playerid]=DB_GetFieldIntByName(r,"interior"); World[playerid]=DB_GetFieldIntByName(r,"world");
    DB_FreeResultSet(r);
    format(q,sizeof q,"INSERT OR IGNORE INTO character_wounds(account_id) VALUES(%d);",Account[playerid]); if(!SQL(q)) return false;
    format(q,sizeof q,"SELECT bleeding,fracture FROM character_wounds WHERE account_id=%d;",Account[playerid]);r=DB_ExecuteQuery(Database,q);
    if(!r || DB_GetRowCount(r)!=1) { if(r) DB_FreeResultSet(r); return false; }
    Bleeding[playerid]=DB_GetFieldInt(r,0)!=0; Fracture[playerid]=DB_GetFieldInt(r,1)!=0;
    DB_FreeResultSet(r); HudLoadPreference(playerid); return Healthy && LoadCoopState(playerid) && LivingLoadPerks(playerid);
}
stock bool:Login(playerid,const token[]) {
    new name[MAX_PLAYER_NAME]; GetPlayerName(playerid,name,sizeof name);
    for(new i;name[i];i++) if(!((name[i]>='A' && name[i]<='Z')||(name[i]>='a' && name[i]<='z')||(name[i]>='0' && name[i]<='9')||name[i]=='_')) return false;
    new q[256]; format(q,sizeof q,"SELECT id,salt,token_hash FROM accounts WHERE name='%s';",name);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || DB_GetRowCount(r)!=1) { if(r) DB_FreeResultSet(r); return false; }
    new id=DB_GetFieldInt(r),salt[65],expected[65],actual[65];
    DB_GetFieldStringByName(r,"salt",salt,sizeof salt); DB_GetFieldStringByName(r,"token_hash",expected,sizeof expected); DB_FreeResultSet(r);
    SHA256_Hash(token,salt,actual,sizeof actual);
    if(strcmp(expected,actual,false)!=0) return false;
    for(new p;p<MAX_PLAYERS;p++) if(p!=playerid && Auth[p] && Account[p]==id) return false;
    Account[playerid]=id;
    if(!LoadCharacter(playerid)) return false;
    Auth[playerid]=true;
    if(!RaidPrepareLogin(playerid) || !PrepareFirstCampSpawn(playerid)) {Auth[playerid]=false;return false;}
    return true;
}
