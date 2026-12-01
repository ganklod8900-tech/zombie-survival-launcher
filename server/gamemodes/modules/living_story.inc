new LWStoryPhase,LWStoryAnchor,LWConvoyVehicle=INVALID_VEHICLE_ID;
new const LWStoryNames[7][]={
    "GIVE SURVIVORS A HOME","DEVELOP A SETTLEMENT TO TIER 2","RECOVER MILITARY BUNKER INTEL","SECURE TWO DISTRICTS","ESCORT THE SUPPLY CONVOY","EVACUATE YOUR TEAM","CAMPAIGN COMPLETE"
}
;
new const Float:LWConvoyRoute[3][3]={
    {
        1500.0,-1730.0,13.5
    }
    ,{
        2000.0,-1730.0,13.5
    }
    ,{
        2420.0,-1660.0,13.5
    }
}
;
stock StoryRefresh() {
    LWStoryPhase=Scalar("SELECT phase FROM lws_story WHERE id=1;");
    LWStoryAnchor=Scalar("SELECT anchor FROM lws_story WHERE id=1;");
}
stock bool:StoryAdvance() {
    if(!SQL("BEGIN IMMEDIATE;"))return false;
    StoryRefresh();
    new bool:done,q[300];
    switch(LWStoryPhase){
        case 0:{
            format(q,sizeof q,"SELECT count(*) FROM lws_events WHERE kind=0 AND id>%d;",LWStoryAnchor);
            done=Scalar(q)>0;
        }
        case 1:done=Scalar("SELECT count(*) FROM lws_camps WHERE tier>=2;")>0;
        case 2:{
            format(q,sizeof q,"SELECT count(*) FROM lws_events WHERE kind=2 AND source LIKE 'raid:3:%%' AND id>%d;",LWStoryAnchor);
            done=Scalar(q)>0;
        }
        case 3:done=Scalar("SELECT count(*) FROM districts WHERE powered=1 AND defense>=50;")>=2;
        case 4:{
            format(q,sizeof q,"SELECT count(*) FROM lws_events WHERE kind=4 AND id>%d;",LWStoryAnchor);
            done=Scalar(q)>0;
        }
        case 5:{
            format(q,sizeof q,"SELECT count(*) FROM lws_events WHERE kind=5 AND id>%d;",LWStoryAnchor);
            done=Scalar(q)>0;
        }
    }
    if(done){
        format(q,sizeof q,"INSERT OR IGNORE INTO lws_story_claims VALUES(%d,%d);",LWStoryPhase,gettime());
        if(!SQL(q))return Rollback();
        if(Scalar("SELECT changes();")==1){
            for(new c;c<3;c++)if(!LivingAddStock(c,0,2)||!LivingAddStock(c,1,2))return Rollback();
        }
        format(q,sizeof q,"UPDATE lws_story SET phase=phase+1,anchor=(SELECT COALESCE(max(id),0) FROM lws_events) WHERE id=1 AND phase=%d;",LWStoryPhase);
        if(!SQL(q)||Scalar("SELECT changes();")!=1)return Rollback();
    }
    if(!SQL("COMMIT;"))return Rollback();
    StoryRefresh();
    return true;
}
stock ConvoyLoad() {
    if(LWConvoyVehicle!=INVALID_VEHICLE_ID){
        DestroyVehicle(LWConvoyVehicle);
        LWConvoyVehicle=INVALID_VEHICLE_ID;
    }
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT active,x,y,z,angle,hp FROM lws_convoy WHERE id=1;");
    if(!r)return 0;
    if(DB_GetFieldInt(r,0)){
        LWConvoyVehicle=CreateVehicle(498,DB_GetFieldFloat(r,1),DB_GetFieldFloat(r,2),DB_GetFieldFloat(r,3),DB_GetFieldFloat(r,4),43,43,-1);
        if(LWConvoyVehicle!=INVALID_VEHICLE_ID){
            SetVehicleHealth(LWConvoyVehicle,DB_GetFieldFloat(r,5));
            SetVehicleParamsEx(LWConvoyVehicle,1,0,0,0,0,0,1);
        }
    }
    DB_FreeResultSet(r);
    return 1;
}
stock bool:ConvoyStart(p,bool:place=true) {
    if(LWStoryPhase!=4||DownUntil[p]||(place&&(GetPlayerVirtualWorld(p)!=0||GetPlayerInterior(p)!=0||!IsPlayerInRangeOfPoint(p,12.0,1370.0,-1640.0,13.5)))||!BeginPlayer(p))return false;
    if(!SQL("UPDATE lws_convoy SET cycle=cycle+1,active=1,route=0,remaining=900,x=1370,y=-1640,z=13.5,angle=90,hp=1000 WHERE id=1 AND active=0;")||Scalar("SELECT changes();")!=1||!CommitPlayer(p,"convoy_start"))return Rollback();
    ConvoyLoad();
    return true;
}
stock ConvoySave() {
    if(LWConvoyVehicle==INVALID_VEHICLE_ID||!IsValidVehicle(LWConvoyVehicle))return 0;
    new Float:x,Float:y,Float:z,Float:a,Float:hp;
    GetVehiclePos(LWConvoyVehicle,x,y,z);
    GetVehicleZAngle(LWConvoyVehicle,a);
    GetVehicleHealth(LWConvoyVehicle,hp);
    if(hp<0.0)hp=0.0;
    if(hp>1000.0)hp=1000.0;
    new q[350];
    format(q,sizeof q,"UPDATE lws_convoy SET x=%.5f,y=%.5f,z=%.5f,angle=%.4f,hp=%.2f WHERE id=1 AND active=1;",x,y,z,a,hp);
    return SQL(q);
}
stock ConvoyTick(seconds,bool:force=false) {
    if((!force&&!LivingHumans())||LWConvoyVehicle==INVALID_VEHICLE_ID)return 0;
    ConvoySave();
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT active,route,remaining,cycle,hp FROM lws_convoy WHERE id=1;");
    if(!r)return 0;
    new active=DB_GetFieldInt(r,0),route=DB_GetFieldInt(r,1),remaining=DB_GetFieldInt(r,2),cycle=DB_GetFieldInt(r,3);
    new Float:hp=DB_GetFieldFloat(r,4);
    DB_FreeResultSet(r);
    if(!active)return 0;
    new driver=INVALID_PLAYER_ID;
    for(new p;p<MAX_PLAYERS;p++)if(Auth[p]&&Spawned[p]&&!DownUntil[p]&&(!IsPlayerNPC(p)||force)&&GetPlayerState(p)==PLAYER_STATE_DRIVER&&GetPlayerVehicleID(p)==LWConvoyVehicle){
        driver=p;
        break;
    }
    remaining-=seconds;
    new Float:x,Float:y,Float:z;
    GetVehiclePos(LWConvoyVehicle,x,y,z);
    EmitNoise(19000,x,y,z,200.0,8);
    if(driver!=INVALID_PLAYER_ID&&route<3){
        new Float:dx=x-LWConvoyRoute[route][0],Float:dy=y-LWConvoyRoute[route][1],Float:dz=z-LWConvoyRoute[route][2];
        if(dx*dx+dy*dy+dz*dz<225.0)route++;
    }
    if(!SQL("BEGIN IMMEDIATE;"))return 0;
    new q[300];
    if(route>=3){
        new source[64];
        format(source,sizeof source,"convoy:%d",cycle);
        if(!LivingEvent(4,source,driver==INVALID_PLAYER_ID?0:Account[driver])||!LivingAddStock(0,7,4))return Rollback();
        if(!SQL("UPDATE lws_convoy SET active=0,route=3,remaining=0 WHERE id=1;"))return Rollback();
    }
    else if(remaining<=0||hp<250.0){
        if(!SQL("UPDATE lws_convoy SET active=0,remaining=0 WHERE id=1;"))return Rollback();
    }
    else {
        format(q,sizeof q,"UPDATE lws_convoy SET route=%d,remaining=%d WHERE id=1 AND active=1;",route,remaining);
        if(!SQL(q))return Rollback();
    }
    if(!SQL("COMMIT;"))return Rollback();
    if(route>=3||remaining<=0||hp<250.0){
        DestroyVehicle(LWConvoyVehicle);
        LWConvoyVehicle=INVALID_VEHICLE_ID;
    }
    return 1;
}

stock bool:LivingRadioEvent(p) {new source[64];format(source,sizeof source,"radio:%d",RadioSequence);return LivingEvent(0,source,Account[p]);}
stock bool:LivingEvacEvent(p) {new source[64];format(source,sizeof source,"evac:%d:%d",EvacCycle,Account[p]);return LivingEvent(5,source,Account[p]);}
