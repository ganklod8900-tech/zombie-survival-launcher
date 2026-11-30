new FacilityObject[3][3];
stock RefreshFacilities() {
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT base_id,kind FROM facilities;");if(!r) {FailClosed("facilities read");return 0;}
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        new b=DB_GetFieldInt(r,0)-1,k=DB_GetFieldInt(r,1);
        if(b>=0 && b<3 && k>=0 && k<3 && FacilityObject[b][k]==INVALID_OBJECT_ID) {
            FacilityObject[b][k]=CreateObject(k==0 ? 964:k==1 ? 861:937,BasePos[b][0]+float(k*3)-3.0,BasePos[b][1]+8.0,BasePos[b][2]-0.5,0,0,0);
        }
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);return 1;
}
stock LoadFacilities() {for(new b;b<3;b++) for(new k;k<3;k++) FacilityObject[b][k]=INVALID_OBJECT_ID;return RefreshFacilities();}
stock FacilityKind(const name[]) {if(!strcmp(name,"water",true)) return 0;if(!strcmp(name,"garden",true)) return 1;if(!strcmp(name,"bench",true)) return 2;return -1;}
stock bool:FacilityBuild(playerid,base,kind) {
    if(base<1 || base>3 || kind<0 || kind>2 || !BeginPlayer(playerid)) return false;
    new q[300];format(q,sizeof q,"SELECT count(*) FROM facilities WHERE base_id=%d AND kind=%d;",base,kind);if(Scalar(q)>0 || !Spend(playerid,5,3) || !Spend(playerid,6,2) || (kind==2 && (ItemQty(playerid,8)<1 || !Spend(playerid,7,2)))) return Rollback();
    format(q,sizeof q,"INSERT INTO facilities(base_id,kind,ready_at) VALUES(%d,%d,%d);",base,kind,kind==0 ? gettime()+300:0);
    if(!SQL(q) || !StageXP(playerid,1,10) || !CommitPlayer(playerid,"facility_build")) return Rollback();AcceptXP(playerid,1,10);RefreshFacilities();return true;
}
stock bool:FacilityTend(playerid,base) {
    if(base<1 || base>3 || !BeginPlayer(playerid)) return false;
    new q[300];format(q,sizeof q,"UPDATE facilities SET ready_at=%d WHERE base_id=%d AND kind=1 AND stored=0 AND ready_at=0;",gettime()+900,base);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || !Spend(playerid,1,1) || !CommitPlayer(playerid,"garden_water")) return Rollback();return true;
}
stock bool:FacilityHarvest(playerid,base,kind) {
    if(base<1 || base>3 || kind<0 || kind>1 || !BeginPlayer(playerid)) return false;
    new q[300];format(q,sizeof q,"SELECT stored FROM facilities WHERE base_id=%d AND kind=%d;",base,kind);new count=Scalar(q);
    if(count<=0 || !Grant(playerid,kind==0 ? 1:0,count)) return Rollback();
    format(q,sizeof q,"UPDATE facilities SET stored=0,ready_at=%d WHERE base_id=%d AND kind=%d;",kind==0 ? gettime()+300:0,base,kind);
    if(!SQL(q) || !CommitPlayer(playerid,"facility_harvest")) return Rollback();return true;
}
stock TickFacilities() {
    new q[360];format(q,sizeof q,"UPDATE facilities SET stored=4,ready_at=0 WHERE kind=1 AND ready_at>0 AND ready_at<=%d AND stored=0;",gettime());if(!SQL(q)) {return 0;}
    new weather=GetWeather();
    if(weather==8 || weather==16) {
        format(q,sizeof q,"UPDATE facilities SET stored=MIN(4,stored+1),ready_at=%d WHERE kind=0 AND ready_at<=%d;",gettime()+300,gettime());SQL(q);
    }
    return 1;
}
stock ShowFacilities(playerid) {
    new b=NearBase(playerid);if(!b) return SendClientMessage(playerid,BAD,"Use /facility at a shelter.");
    new q[200];format(q,sizeof q,"SELECT kind,stored,ready_at FROM facilities WHERE base_id=%d ORDER BY kind;",b);new DBResult:r=DB_ExecuteQuery(Database,q);if(!r) return 0;
    new names[3][]={"water","garden","bench"};
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        new msg[140];format(msg,sizeof msg,"%s: stored %d/4; ready at %d (Unix time)",names[DB_GetFieldInt(r,0)],DB_GetFieldInt(r,1),DB_GetFieldInt(r,2));SendClientMessage(playerid,COLOR,msg);DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    SendClientMessage(playerid,COLOR,"/facility build water|garden|bench; /facility tend; /facility harvest water|garden");return 1;
}
