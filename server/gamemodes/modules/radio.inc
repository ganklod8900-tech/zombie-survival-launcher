new RadioSequence,RadioKind=-1,RadioSite,RadioPhase,RadioDeadline,RadioNext;
new RadioActor=INVALID_ACTOR_ID,Text3D:RadioLabel=Text3D:INVALID_3DTEXT_ID;
new const RadioNames[3][]={"Missing group","Medicine delivery","Repair radio relay"};
stock RenderRadio() {
    if(RadioActor!=INVALID_ACTOR_ID) DestroyActor(RadioActor);RadioActor=INVALID_ACTOR_ID;
    if(RadioLabel!=Text3D:INVALID_3DTEXT_ID) Delete3DTextLabel(RadioLabel);RadioLabel=Text3D:INVALID_3DTEXT_ID;
    if(RadioKind>=0 && RadioPhase<2 && RadioDeadline>gettime()) {
        new Float:x=Sites[RadioSite][0],Float:y=Sites[RadioSite][1],Float:z=Sites[RadioSite][2];new label[120];format(label,sizeof label,"RADIO: %s | /radio",RadioNames[RadioKind]);RadioLabel=Create3DTextLabel(label,COLOR,x-3.0,y,z+2,50.0,0);
        if(RadioKind==0 && RadioPhase==0) {RadioActor=CreateActor(50,x-3,y,z,0);SetActorInvulnerable(RadioActor,true);}
    }
}
stock bool:LoadRadio() {
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT sequence,kind,site,phase,deadline,next_at FROM radio_job WHERE id=1;");if(!r || DB_GetRowCount(r)!=1) {if(r) DB_FreeResultSet(r);FailClosed("radio state");return false;}
    RadioSequence=DB_GetFieldInt(r,0);RadioKind=DB_GetFieldInt(r,1);RadioSite=DB_GetFieldInt(r,2);RadioPhase=DB_GetFieldInt(r,3);RadioDeadline=DB_GetFieldInt(r,4);RadioNext=DB_GetFieldInt(r,5);DB_FreeResultSet(r);RenderRadio();return true;
}
stock bool:AdvanceRadio(now) {
    if(RadioDeadline<=now && (RadioActor!=INVALID_ACTOR_ID || RadioLabel!=Text3D:INVALID_3DTEXT_ID)) RenderRadio();
    if(!SQL("BEGIN IMMEDIATE;")) return false;new q[400];format(q,sizeof q,"UPDATE radio_job SET sequence=sequence+1,kind=(sequence+2)%%3,site=(sequence*3+6)%%10,phase=0,deadline=%d,next_at=%d,claimed_by=NULL WHERE id=1 AND deadline<=%d AND next_at<=%d;",now+1200,now+1800,now,now);
    if(!SQL(q)) return Rollback();new changed=Scalar("SELECT changes();");if(!SQL("COMMIT;")) return Rollback();if(changed) LoadRadio();return changed!=0;
}
stock bool:RadioAction(playerid,const action[],bool:checkPlace=true) {
    if(RadioKind<0 || DownUntil[playerid] || RadioDeadline<=gettime() || RadioPhase>=2) return false;
    new bool:report=RadioKind==0 && RadioPhase==1;
    if(checkPlace && (GetPlayerState(playerid)!=PLAYER_STATE_ONFOOT || GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0 || (report ? (NearBase(playerid)==0 && SafeDistrict(playerid)<0):!IsPlayerInRangeOfPoint(playerid,6.0,Sites[RadioSite][0],Sites[RadioSite][1],Sites[RadioSite][2])))) return false;
    if(!BeginPlayer(playerid)) return false;new q[400];
    if(RadioKind==0 && RadioPhase==0) {
        if(strcmp(action,"search",true)) return Rollback();format(q,sizeof q,"UPDATE radio_job SET phase=1 WHERE id=1 AND sequence=%d AND phase=0 AND deadline>%d;",RadioSequence,gettime());
        if(!SQL(q) || Scalar("SELECT changes();")!=1 || !CommitPlayer(playerid,"radio_group_found")) return Rollback();LoadRadio();return true;
    }
    if((report && strcmp(action,"return",true)) || (RadioKind==1 && strcmp(action,"deliver",true)) || (RadioKind==2 && strcmp(action,"repair",true))) return Rollback();
    format(q,sizeof q,"UPDATE radio_job SET phase=2,claimed_by=%d WHERE id=1 AND sequence=%d AND phase=%d AND deadline>%d;",Account[playerid],RadioSequence,RadioPhase,gettime());
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    if((RadioKind==0 && (!Spend(playerid,0,1) || !Spend(playerid,1,1))) || (RadioKind==1 && !Spend(playerid,2,2)) || (RadioKind==2 && (!Spend(playerid,7,2) || !Spend(playerid,6,2)))) return Rollback();
    if(!Grant(playerid,RadioKind==2 ? 4:2,2)) return Rollback();
    format(q,sizeof q,"INSERT INTO radio_claims VALUES(%d,%d,%d);",RadioSequence,Account[playerid],gettime());if(!SQL(q)) return Rollback();
    if(RadioKind==2) {format(q,sizeof q,"UPDATE world_state SET value='%d' WHERE key='relay_until';",gettime()+3600);if(!SQL(q)) return Rollback();}
    format(q,sizeof q,"UPDATE characters SET cash=cash+150 WHERE account_id=%d;",Account[playerid]);if(!SQL(q) || (report && !LivingRadioEvent(playerid)) || !StageXP(playerid,0,20) || !CommitPlayer(playerid,"radio_complete")) return Rollback();Cash[playerid]+=150;AcceptXP(playerid,0,20);if(Spawned[playerid]) GivePlayerMoney(playerid,150);LoadRadio();return true;
}
stock ShowRadio(playerid) {
    if(RadioKind<0 || RadioPhase>=2 || RadioDeadline<=gettime()) {new msg[110];format(msg,sizeof msg,"Radio quiet. Next job in %ds.",RadioNext>gettime() ? RadioNext-gettime():0);SendClientMessage(playerid,COLOR,msg);return 1;}
    new msg[140];format(msg,sizeof msg,"Radio: %s | phase %d | %.0f %.0f %.1f | %ds left",RadioNames[RadioKind],RadioPhase,Sites[RadioSite][0],Sites[RadioSite][1],Sites[RadioSite][2],RadioDeadline-gettime());SendClientMessage(playerid,COLOR,msg);SendClientMessage(playerid,COLOR,"/radio search then /radio return at a shelter; /radio deliver: medkit 2; /radio repair: parts 2 + scrap 2.");SetPlayerMapIcon(playerid,23,Sites[RadioSite][0],Sites[RadioSite][1],Sites[RadioSite][2],47,COLOR,MAPICON_GLOBAL);return 1;
}

new RadioChatAfter[MAX_PLAYERS];
stock RadioTransmit(playerid,const body[]) {
    if(!Auth[playerid] || RadioChatAfter[playerid]>gettime()) return 0;
    new clean[97],n;
    for(new i;body[i] && n<96;i++) if(body[i]>=32 && body[i]!='{' && body[i]!='}') clean[n++]=body[i];clean[n]=0;
    if(!n) return 0;RadioChatAfter[playerid]=gettime()+2;
    new name[MAX_PLAYER_NAME],line[144];GetPlayerName(playerid,name,sizeof name);format(line,sizeof line,"[RADIO] %s: %s",name,clean);
    new bool:global=Scalar("SELECT CAST(value AS INTEGER) FROM world_state WHERE key='relay_until';")>gettime();new Float:x,Float:y,Float:z;GetPlayerPos(playerid,x,y,z);
    for(new p;p<MAX_PLAYERS;p++) if(Auth[p] && IsPlayerConnected(p) && (global || (GetPlayerInterior(p)==GetPlayerInterior(playerid) && GetPlayerVirtualWorld(p)==GetPlayerVirtualWorld(playerid) && IsPlayerInRangeOfPoint(p,300.0,x,y,z)))) SendClientMessage(p,COLOR,"%s",line);
    return 1;
}
