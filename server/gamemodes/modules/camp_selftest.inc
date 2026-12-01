stock CampSelfTest() {
    new actors,objects;
    for(new c;c<CAMP_COUNT;c++) {
        Test(CampObjectCount[c]>=24 && CampObjectCount[c]<=40,"camp has bounded scene budget");
        for(new i;i<CampObjectCount[c];i++) {
            Test(IsValidObject(CampObjects[c][i]),"camp prop created by actual object native");
            objects++;
        }
        for(new a;a<4;a++) {
            Test(IsValidActor(CampActors[c][a]) && IsActorInvulnerable(CampActors[c][a]),"camp staff created without consuming NPC slots");
            actors++;
        }
        for(new slot;slot<4;slot++) {
            new Float:x,Float:y,Float:z,Float:angle;
            Test(CampSpawnPoint(c,slot,x,y,z,angle)!=0 && CampAt(x,y,z)==c,"every camp spawn pad is inside its protected area");
            for(new i;i<CampObjectCount[c];i++) {
                new Float:a,Float:b,Float:d;
                GetObjectPos(CampObjects[c][i],a,b,d);
                Test((x-a)*(x-a)+(y-b)*(y-b)>4.0,"spawn pad clear of camp props");
            }
        }
    }
    Test(actors==12 && objects==84,"all three camp scenes load exactly once");
    Test(CampAt(0.0,0.0,20.0)<0 && CampAt(CampPos[0][0],CampPos[0][1],CampPos[0][2]+20.0)<0,"camp protection has spatial and height limits");
    new bool:spawnSafe=true;
    for(new c;c<CAMP_COUNT;c++) for(new attempt;attempt<100;attempt++) {
        new Float:x,Float:y;
        if(InfectedSpawnPoint(CampPos[c][0],CampPos[c][1],CampPos[c][2],x,y) && CampAt(x,y,CampPos[c][2],75.0)>=0) spawnSafe=false;
    }
    Test(spawnSafe,"infected spawn selection excludes every camp perimeter");
    Test(HudPercent(-5.0)==0 && HudPercent(45.1)==45 && HudPercent(140.0)==100,"HUD percentages clamp safely");
    new p=NPC_Create("ZS_CampHudProbe");
    Test(NPC_IsValid(p),"camp HUD native test actor");
    if(!NPC_IsValid(p)) return 0;
    NPC_Spawn(p);
    TestCharacter(p,"__campcheck");
    Test(FreshCampCharacter(p) && PrepareFirstCampSpawn(p),"new account gets a persisted random camp spawn");
    Test(CampAt(PX[p],PY[p],PZ[p])>=0 && Revision[p]==1,"first camp position is committed once");
    PX[p]=1500.0;
    PY[p]=-1400.0;
    PZ[p]=13.5;
    Test(SavePlayer(p) && LoadCharacter(p) && PrepareFirstCampSpawn(p) && PX[p]==1500.0,"reconnect keeps an existing saved position");
    NPC_SetPos(p,CampPos[0][0],CampPos[0][1],CampPos[0][2]);
    Spawned[p]=true;
    HP[p]=70.0;
    Test(IsCampProtected(p) && !Hurt(p,30.0,true) && HP[p]==70.0,"infected physical damage is rejected inside camp");
    Bleeding[p]=true;
    Fracture[p]=true;
    Infection[p]=40.0;
    Test(CampTreatment(p) && Cash[p]==450 && HP[p]==100.0 && !Bleeding[p] && !Fracture[p] && Infection[p]==40.0,"camp medic commits fee and wounds but preserves infection");
    Test(!CampTreatment(p) && Cash[p]==450,"full-health medic cannot charge twice");
    Test(HudCreate(p) && IsValidPlayerTextDraw(p,SurvivalHUD[p][0]),"compact player HUD created through actual natives");
    Hunger[p]=80.0;
    Thirst[p]=60.0;
    Infection[p]=40.0;
    HudUpdate(p);
    new value[64];
    PlayerTextDrawGetString(p,SurvivalHUD[p][4],value,sizeof value);
    Test(!strcmp(value,"80"),"HUD displays numeric needs without game-text banners");
    new Float:w,Float:h;
    PlayerTextDrawGetTextSize(p,SurvivalHUD[p][6],w,h);
    Test(floatabs(w-76.8)<0.01 && h==3.0,"HUD bar width follows the current stat");
    DownUntil[p]=gettime()+60;
    HudUpdate(p);
    PlayerTextDrawGetString(p,SurvivalHUD[p][2],value,sizeof value);
    Test(strfind(value,"DOWNED")==0,"downed countdown uses the compact HUD");
    DownUntil[p]=0;
    ZKind[7]=1;
    ZScreamAfter[7]=0;
    Test(!ScreamInfected(7,p,CampPos[0][0],CampPos[0][1],CampPos[0][2]),"screamer cannot target a protected camp");
    NPC_SetPos(p,1400.0,-1400.0,13.5);
    ScreamNoticeAfter[p]=0;
    Test(ScreamInfected(7,p,1400.0,-1400.0,13.5)!=0,"screamer threat remains active outside camps");
    HudUpdate(p);
    Test(IsPlayerTextDrawVisible(p,SurvivalHUD[p][16]),"active threat notice is visible");
    new after=ScreamNoticeAfter[p];
    ZKind[17]=1;
    ZScreamAfter[17]=0;
    Test(ScreamInfected(17,p,1400.0,-1400.0,13.5) && ScreamNoticeAfter[p]==after,"multiple screamers share one player warning cooldown");
    HudNoticeUntil[p]=gettime()-1;
    HudUpdate(p);
    Test(!IsPlayerTextDrawVisible(p,SurvivalHUD[p][16]),"expired threat notice is removed");
    new PlayerText:old=SurvivalHUD[p][0];
    HudDestroy(p);
    Test(!IsValidPlayerTextDraw(p,old),"HUD resources are destroyed on disconnect");
    new q[160];
    format(q,sizeof q,"DELETE FROM events WHERE account_id=%d;",Account[p]);
    SQL(q);
    format(q,sizeof q,"DELETE FROM accounts WHERE id=%d;",Account[p]);
    SQL(q);
    Auth[p]=false;
    Spawned[p]=false;
    DownUntil[p]=0;
    NPC_Destroy(p);
    return 1;
}
