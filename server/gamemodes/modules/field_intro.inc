// One short, optional expedition. The checkpoint and reward belong to the account.
stock FieldIntroRead(p,&stage,&site) {
    new q[160];format(q,sizeof q,"SELECT stage,target FROM field_intro WHERE account=%d;",Account[p]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    stage=0;site=-1;
    if(!r) return 0;
    if(DB_GetRowCount(r)) {stage=DB_GetFieldInt(r,0);site=DB_GetFieldInt(r,1);}
    DB_FreeResultSet(r);return 1;
}
stock bool:FieldDiscover(p,site) {
    new q[180];format(q,sizeof q,"INSERT OR IGNORE INTO field_discovery VALUES(%d,%d);",Account[p],site);
    return SQL(q);
}
// Called in the cache's transaction so the saved loot and objective agree.
stock bool:FieldStageCache(p,site) {
    new q[190];format(q,sizeof q,"UPDATE field_intro SET stage=2 WHERE account=%d AND stage=1 AND target=%d;",Account[p],site);
    return FieldDiscover(p,site) && SQL(q);
}
stock bool:FieldStageStreet(p) {
    new q[220];format(q,sizeof q,"INSERT INTO field_intro VALUES(%d,2,-1) ON CONFLICT(account) DO UPDATE SET stage=2 WHERE field_intro.stage<2;",Account[p]);
    return SQL(q) && Scalar("SELECT changes();")==1;
}
stock bool:FieldIntroStart(p,site) {
    if(site<0 || site>=sizeof WorldLocation || !RoadCacheActive[site] || PlayerCamp(p)<0 || DownUntil[p] ||
       !IsPlayerInRangeOfPoint(p,1500.0,RoadCachePos[site][0],RoadCachePos[site][1],RoadCachePos[site][2]) || !BeginPlayer(p)) return false;
    new q[220];format(q,sizeof q,"INSERT INTO field_intro VALUES(%d,1,%d) ON CONFLICT(account) DO UPDATE SET stage=1,target=excluded.target WHERE field_intro.stage<=1;",Account[p],site);
    return (SQL(q) && Scalar("SELECT changes();")==1 && CommitPlayer(p,"field_intro_start")) || Rollback();
}
stock bool:FieldIntroFinish(p) {
    if(PlayerCamp(p)<0 || DownUntil[p] || !BeginPlayer(p)) return false;
    new q[250];format(q,sizeof q,"UPDATE field_intro SET stage=3 WHERE account=%d AND stage=2;",Account[p]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || BagSize(p)>18 || LockpickCount(p)>=5) return Rollback();
    format(q,sizeof q,"INSERT INTO lockpick_tools VALUES(%d,1) ON CONFLICT(account_id) DO UPDATE SET qty=qty+1;",Account[p]);
    if(!SQL(q) || !Grant(p,10,1) || !CommitPlayer(p,"field_intro_finish")) return Rollback();
    return true;
}
