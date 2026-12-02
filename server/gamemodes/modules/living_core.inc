#define LW_CAMP_COUNT 3
stock LivingScalar(const query[]) {
    return Scalar(query);
}
stock bool:LivingEvent(kind,const source[],account=0) {
    new q[350];
    if(account>0) format(q,sizeof q,"INSERT OR IGNORE INTO lws_events(kind,source,account_id,at) VALUES(%d,'%s',%d,%d);",kind,source,account,gettime());
    else format(q,sizeof q,"INSERT OR IGNORE INTO lws_events(kind,source,at) VALUES(%d,'%s',%d);",kind,source,gettime());
    return SQL(q);
}
stock bool:LivingLoadPerks(p) {
    for(new k;k<4;k++) LWPerks[p][k]=0;
    if(!LivingReady) return true;
    new q[180];
    format(q,sizeof q,"SELECT kind,rank FROM lws_perks WHERE account_id=%d;",Account[p]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r)return false;
    for(new i,n=DB_GetRowCount(r);i<n;i++){
        new k=DB_GetFieldInt(r,0);
        if(k>=0&&k<4)LWPerks[p][k]=DB_GetFieldInt(r,1);
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    return true;
}
stock LivingRank(p,kind) {
    return kind>=0&&kind<4?LWPerks[p][kind]:0;
}
stock bool:LivingBuyPerk(p,kind,bool:place=true) {
    if(kind<0||kind>3||DownUntil[p]||LWPerks[p][kind]>=3||(place&&!NearBase(p))||!BeginPlayer(p))return false;
    new q[300];
    format(q,sizeof q,"SELECT COALESCE(sum(rank),0) FROM lws_perks WHERE account_id=%d;",Account[p]);
    if(Scalar(q)>=(XP[p][0]+XP[p][1]+XP[p][2])/100)return Rollback();
    format(q,sizeof q,"INSERT INTO lws_perks(account_id,kind,rank) VALUES(%d,%d,1) ON CONFLICT(account_id,kind) DO UPDATE SET rank=rank+1 WHERE rank<3;",Account[p],kind);
    if(!SQL(q)||Scalar("SELECT changes();")!=1||!CommitPlayer(p,"perk_unlock"))return Rollback();
    LWPerks[p][kind]++;
    return true;
}
stock bool:LivingRefresh() {
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT id,tier,defense,morale,heat FROM lws_camps ORDER BY id;");
    if(!r||DB_GetRowCount(r)!=3){
        if(r)DB_FreeResultSet(r);
        return false;
    }
    for(new i;i<3;i++){
        new c=DB_GetFieldInt(r,0);
        LWTier[c]=DB_GetFieldInt(r,1);
        LWDefense[c]=DB_GetFieldInt(r,2);
        LWMorale[c]=DB_GetFieldInt(r,3);
        LWHeat[c]=DB_GetFieldInt(r,4);
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    return true;
}
stock bool:LivingAtCamp(p,c) {
    return c>=0&&c<3&&!DownUntil[p]&&GetPlayerInterior(p)==0&&GetPlayerVirtualWorld(p)==0&&IsPlayerInRangeOfPoint(p,35.0,CampPos[c][0],CampPos[c][1],CampPos[c][2]);
}
stock LivingStock(c,item) {
    new q[150];
    format(q,sizeof q,"SELECT qty FROM lws_stock WHERE camp=%d AND item=%d;",c,item);
    return Scalar(q);
}
stock bool:LivingAddStock(c,item,amount) {
    new q[240];
    format(q,sizeof q,"INSERT INTO lws_stock VALUES(%d,%d,%d) ON CONFLICT(camp,item) DO UPDATE SET qty=MIN(500,qty+%d);",c,item,amount,amount);
    return SQL(q);
}
stock bool:LivingSpendStock(c,item,amount) {
    new q[220];
    format(q,sizeof q,"UPDATE lws_stock SET qty=qty-%d WHERE camp=%d AND item=%d AND qty>=%d;",amount,c,item,amount);
    return SQL(q)&&Scalar("SELECT changes();")==1;
}
stock bool:LivingDonate(p,c,item,count,bool:place=true) {
    if(c<0||c>2||item<0||item>=ITEMS||count<1||count>20||DownUntil[p]||(place&&!LivingAtCamp(p,c))||LivingStock(c,item)+count>500||!BeginPlayer(p))return false;
    if(!Spend(p,item,count)||!LivingAddStock(c,item,count)||!CommitPlayer(p,"settlement_donate"))return Rollback();
    return true;
}
stock bool:LivingUpgrade(p,c,bool:place=true) {
    if(c<0||c>2||LWTier[c]>=3||DownUntil[p]||(place&&!LivingAtCamp(p,c))||!BeginPlayer(p))return false;
    new next=LWTier[c]+1,q[300];
    format(q,sizeof q,"UPDATE lws_camps SET project=%d,remaining=%d WHERE id=%d AND project=0 AND tier=%d;",next,180*next-30*LivingRank(p,3),c,LWTier[c]);
    if(!SQL(q)||Scalar("SELECT changes();")!=1||!LivingSpendStock(c,5,5*next)||!LivingSpendStock(c,6,4*next)||!LivingSpendStock(c,7,2*next)||!CommitPlayer(p,"settlement_project"))return Rollback();
    return true;
}
stock bool:LivingRecruit(p,c,bool:place=true) {
    if(c<0||c>2||DownUntil[p]||(place&&!LivingAtCamp(p,c))||!BeginPlayer(p))return false;
    new q[240];
    format(q,sizeof q,"SELECT count(*) FROM lws_residents WHERE camp=%d;",c);
    if(Scalar(q)>=2+2*LWTier[c]||!LivingSpendStock(c,0,2)||!LivingSpendStock(c,1,2))return Rollback();
    format(q,sizeof q,"INSERT INTO lws_residents(camp) VALUES(%d);",c);
    if(!SQL(q))return Rollback();
    new source[64];
    format(source,sizeof source,"recruit:%d",Scalar("SELECT last_insert_rowid();"));
    if(!LivingEvent(0,source,Account[p])||!CommitPlayer(p,"resident_rescued"))return Rollback();
    return true;
}
stock bool:LivingAssign(p,resident,job,bool:place=true) {
    if(job<1||job>4||DownUntil[p])return false;
    new q[240];
    format(q,sizeof q,"SELECT camp FROM lws_residents WHERE id=%d;",resident);
    new c=Scalar(q);
    format(q,sizeof q,"SELECT count(*) FROM lws_residents WHERE id=%d;",resident);
    if(Scalar(q)!=1||((job==2||job==4)&&LWTier[c]<2)||(place&&!LivingAtCamp(p,c))||!BeginPlayer(p))return false;
    format(q,sizeof q,"UPDATE lws_residents SET job=%d,remaining=180,ready=0,epoch=epoch+1 WHERE id=%d AND job=0;",job,resident);
    if(!SQL(q)||Scalar("SELECT changes();")!=1||!LivingSpendStock(c,0,1)||!LivingSpendStock(c,1,1)||!CommitPlayer(p,"resident_task"))return Rollback();
    return true;
}
stock bool:LivingCollect(p,resident,bool:place=true) {
    new q[220];
    format(q,sizeof q,"SELECT camp,job FROM lws_residents WHERE id=%d AND ready=1;",resident);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r)return false;
    if(!DB_GetRowCount(r)){
        DB_FreeResultSet(r);
        return false;
    }
    new c=DB_GetFieldInt(r,0),job=DB_GetFieldInt(r,1);
    DB_FreeResultSet(r);
    if(DownUntil[p]||(place&&!LivingAtCamp(p,c))||!BeginPlayer(p))return false;
    format(q,sizeof q,"UPDATE lws_residents SET job=0,ready=0,remaining=0 WHERE id=%d AND ready=1;",resident);
    if(!SQL(q)||Scalar("SELECT changes();")!=1)return Rollback();
    if(job==3){
        format(q,sizeof q,"UPDATE lws_camps SET defense=MIN(100,defense+20),morale=MIN(100,morale+5) WHERE id=%d;",c);
        if(!SQL(q))return Rollback();
    }
    else if(!LivingAddStock(c,job==1?6:job==2?0:10,job==1?2+LWTier[c]:job==2?3+LWTier[c]:1+LWTier[c]))return Rollback();
    if(LWTier[c]>=2 && ((c==0 && job==4) || (c!=0 && job==1)) && !LivingAddStock(c,c==0?2:c==1?7:4,1)) return Rollback();
    if(!CommitPlayer(p,"resident_collect"))return Rollback();
    LivingRefresh();
    return true;
}
stock LivingHumans() {
    new n;
    for(new p;p<MAX_PLAYERS;p++)if(Auth[p]&&Spawned[p]&&!IsPlayerNPC(p))n++;
    return n;
}
stock LivingOccupied(c) {
    for(new p;p<MAX_PLAYERS;p++)if(Auth[p]&&Spawned[p]&&!DownUntil[p]&&!IsPlayerNPC(p)&&GetPlayerVirtualWorld(p)==0&&IsPlayerInRangeOfPoint(p,70.0,CampPos[c][0],CampPos[c][1],CampPos[c][2]))return 1;
    return 0;
}
stock bool:LivingCampTick(seconds,bool:force=false) {
    if(!force&&!LivingHumans())return true;
    if(!SQL("BEGIN IMMEDIATE;"))return false;
    new q[400];
    for(new c;c<3;c++) {
        format(q,sizeof q,"UPDATE lws_camps SET rations=MAX(0,rations-%d),heat=MAX(0,%d-1) WHERE id=%d;",seconds,LWHeat[c],c);
        if(!SQL(q))return Rollback();
        if(force||LivingOccupied(c)) {
            format(q,sizeof q,"UPDATE lws_camps SET remaining=MAX(0,remaining-%d) WHERE id=%d AND project>0;",seconds,c);
            if(!SQL(q))return Rollback();
        }
        format(q,sizeof q,"SELECT project FROM lws_camps WHERE id=%d AND project>0 AND remaining=0;",c);
        new tier=Scalar(q);
        if(tier>0){
            format(q,sizeof q,"UPDATE lws_camps SET tier=project,project=0,defense=100,morale=MIN(100,morale+10) WHERE id=%d AND project>0 AND remaining=0;",c);
            if(!SQL(q))return Rollback();
            new source[64];
            format(source,sizeof source,"settlement:%d:%d",c,tier);
            if(!LivingEvent(1,source))return Rollback();
        }
        format(q,sizeof q,"SELECT rations FROM lws_camps WHERE id=%d;",c);
        if(Scalar(q)==0){
            format(q,sizeof q,"SELECT count(*) FROM lws_residents WHERE camp=%d;",c);
            new pop=Scalar(q),food=LivingStock(c,0),water=LivingStock(c,1),fed=food>=pop&&water>=pop;
            if(pop>0&&fed){
                if(!LivingSpendStock(c,0,pop)||!LivingSpendStock(c,1,pop))return Rollback();
            }
            format(q,sizeof q,"UPDATE lws_camps SET rations=300,morale=MAX(0,MIN(100,morale+%d)) WHERE id=%d;",fed?2:-10,c);
            if(!SQL(q))return Rollback();
        }
    }
    format(q,sizeof q,"UPDATE lws_residents SET remaining=MAX(0,remaining-%d),ready=CASE WHEN remaining<=%d THEN 1 ELSE ready END WHERE job>0 AND ready=0;",seconds,seconds);
    if(!SQL(q)||!SQL("COMMIT;"))return Rollback();
    return LivingRefresh();
}
stock LivingNoise(Float:x,Float:y,Float:z,Float:radius) {
    if(!LivingReady||radius<60.0)return 0;
    for(new c;c<3;c++)if((x-CampPos[c][0])*(x-CampPos[c][0])+(y-CampPos[c][1])*(y-CampPos[c][1])<360000.0&&floatabs(z-CampPos[c][2])<80.0){
        LWHeat[c]+=radius>150.0?3:1;
        if(LWHeat[c]>100)LWHeat[c]=100;
    }
    return 1;
}
stock bool:LivingNPCBudget() {
    new count;
    for(new s;s<ZCOUNT;s++)if(NPC_IsValid(Zombie[s]))count++;
    return count<ZombieLimit&&count<ZCOUNT;
}
