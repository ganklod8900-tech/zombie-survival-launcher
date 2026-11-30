new EventSequence,EventKind=-1,EventSite,EventEnd,EventNext,EventClaim;
new EventObject=INVALID_OBJECT_ID,EventActor=INVALID_ACTOR_ID,Text3D:EventLabel=Text3D:INVALID_3DTEXT_ID;
new const EventNames[4][]={"Crashed helicopter","Survivor distress signal","Infected convoy","Power failure"};
stock ClearEventObjects() {if(EventObject!=INVALID_OBJECT_ID) DestroyObject(EventObject);if(EventActor!=INVALID_ACTOR_ID) DestroyActor(EventActor);if(EventLabel!=Text3D:INVALID_3DTEXT_ID) Delete3DTextLabel(EventLabel);EventObject=INVALID_OBJECT_ID;EventActor=INVALID_ACTOR_ID;EventLabel=Text3D:INVALID_3DTEXT_ID;}
stock RenderWorldEvent() {
    ClearEventObjects();GridOff=EventKind==3 && EventEnd>gettime() && !EventClaim;
    if(EventKind>=0 && EventEnd>gettime() && !EventClaim) {
        new Float:x=Sites[EventSite][0],Float:y=Sites[EventSite][1],Float:z=Sites[EventSite][2],msg[128];
        if(EventKind==1) {EventActor=CreateActor(162,x+2.0,y,z,0.0);SetActorInvulnerable(EventActor,true);}else EventObject=CreateObject(EventKind==0 ? 10757:EventKind==2 ? 12957:929,x+3.0,y,z-0.4,0,0,0);
        format(msg,sizeof msg,"%s /event claim (survivor: medkit; power: parts)",EventNames[EventKind]);EventLabel=Create3DTextLabel(msg,COLOR,x,y,z+2.0,60.0,0);
    }
    RefreshGenerators();
}
stock bool:LoadWorldEvent() {
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT sequence,kind,site,ends_at,next_at,COALESCE(claimed_by,0) FROM world_event WHERE id=1;");if(!r || DB_GetRowCount(r)!=1) {if(r) DB_FreeResultSet(r);FailClosed("world event load");return false;}
    EventSequence=DB_GetFieldInt(r,0);EventKind=DB_GetFieldInt(r,1);EventSite=DB_GetFieldInt(r,2);EventEnd=DB_GetFieldInt(r,3);EventNext=DB_GetFieldInt(r,4);EventClaim=DB_GetFieldInt(r,5);DB_FreeResultSet(r);RenderWorldEvent();return true;
}
stock bool:AdvanceWorldEvent(now) {
    if(!Healthy || !SQL("BEGIN IMMEDIATE;")) return false;
    new duration=EventSeconds<600 ? EventSeconds-60:600,q[500];format(q,sizeof q,"UPDATE world_event SET sequence=sequence+1,kind=sequence%%4,site=(sequence*3+1)%%10,ends_at=%d,next_at=%d,claimed_by=NULL WHERE id=1 AND ends_at<=%d AND next_at<=%d;",now+duration,now+EventSeconds,now,now);
    if(!SQL(q)) return Rollback();new changed=Scalar("SELECT changes();");
    if(!SQL("COMMIT;")) {return Rollback();}
    if(changed) {LoadWorldEvent();new msg[140];format(msg,sizeof msg,"WORLD EVENT: %s. /event shows coordinates; rewards shared only once.",EventNames[EventKind]);SendClientMessageToAll(COLOR,msg);}
    return changed!=0;
}
stock bool:ClaimWorldEvent(playerid,bool:checkPlace=true) {
    if(EventKind<0 || DownUntil[playerid] || (checkPlace && (GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0 || GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT || !IsPlayerInRangeOfPoint(playerid,6.0,Sites[EventSite][0],Sites[EventSite][1],Sites[EventSite][2]))) || !BeginPlayer(playerid)) return false;
    new q[500];format(q,sizeof q,"UPDATE world_event SET claimed_by=%d WHERE id=1 AND sequence=%d AND claimed_by IS NULL AND ends_at>%d;",Account[playerid],EventSequence,gettime());
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || (EventKind==1 && !Spend(playerid,2,1)) || (EventKind==3 && !Spend(playerid,7,1))) return Rollback();
    if(!Grant(playerid,EventKind==2 ? 4:EventKind==3 ? 6:2,2)) return Rollback();
    format(q,sizeof q,"INSERT INTO event_claims(sequence,account_id,at) VALUES(%d,%d,%d);",EventSequence,Account[playerid],gettime());if(!SQL(q)) return Rollback();
    format(q,sizeof q,"UPDATE characters SET cash=cash+100 WHERE account_id=%d;",Account[playerid]);if(!SQL(q) || !StageXP(playerid,0,20)) return Rollback();
    new details[96];format(details,sizeof details,"sequence=%d;kind=%d;site=%d",EventSequence,EventKind,EventSite);
    if(!CommitPlayer(playerid,"world_event",details)) return Rollback();Cash[playerid]+=100;AcceptXP(playerid,0,20);if(Spawned[playerid]) GivePlayerMoney(playerid,100);EventClaim=Account[playerid];RenderWorldEvent();return true;
}
stock ShowWorldEvent(playerid) {
    if(EventKind<0 || EventEnd<=gettime() || EventClaim) {new msg[96];format(msg,sizeof msg,"No unclaimed event. Next scheduled start in %ds.",EventNext>gettime() ? EventNext-gettime():0);return SendClientMessage(playerid,COLOR,msg);}
    new msg[144];format(msg,sizeof msg,"%s: %.0f %.0f %.1f | %ds left | /event claim",EventNames[EventKind],Sites[EventSite][0],Sites[EventSite][1],Sites[EventSite][2],EventEnd-gettime());SendClientMessage(playerid,COLOR,msg);return 1;
}
stock TickWorldEvents() {if(EventKind>=0 && EventEnd<=gettime() && (EventObject!=INVALID_OBJECT_ID || EventActor!=INVALID_ACTOR_ID || GridOff)) RenderWorldEvent();return AdvanceWorldEvent(gettime());}
