stock InteractionSelfTest(p) {
    new kind,id,stamp,cash=Cash[p],revision=Revision[p];
    NPC_SetPos(p,CampPos[0][0]+7.0,CampPos[0][1]-6.0,CampPos[0][2]);
    Test(InteractionPick(p,kind,id,stamp) && kind==2 && id==1,"Alt picks the actual nearby camp medic");
    Test(InteractionOpen(p) && TerminalPage[p]==22 && Cash[p]==cash && Revision[p]==revision,"opening interaction spends no money or supplies");
    NPC_SetPos(p,1400.0,-1400.0,13.3);
    Test(!TerminalChoose(p,0) && Cash[p]==cash && Revision[p]==revision,"leaving an interaction invalidates its pending action");
    new car=CreateVehicle(400,1402.0,-1400.0,13.3,0.0,1,1,-1);
    VehicleID[car]=900001;VDead[car]=false;VLocked[car]=true;
    Test(InteractionPick(p,kind,id,stamp) && kind==3 && id==car && stamp==900001,"Alt captures the nearby car and its durable identity");
    Test(InteractionOpen(p) && TerminalRows[p]==9 && !strcmp(TerminalAction[p][2],"/breakin") && !strcmp(TerminalAction[p][8],"street:search"),"locked car interaction includes keys, break-in, trunk and nearby street search");
    VehicleID[car]=900002;
    Test(!InteractionValid(p) && !TerminalChoose(p,0),"reused vehicle handles cannot redirect a pending interaction");
    VehicleID[car]=0;DestroyVehicle(car);InteractionReset(p);
    NPC_SetPos(p,Sites[0][0],Sites[0][1],Sites[0][2]);
    Test(InteractionPick(p,kind,id,stamp) && kind==4 && id==0,"Alt recognises a supply search location");
    new bag=StageTrace(p,0,0,Sites[0][0]+2.0,Sites[0][1],Sites[0][2],120);
    NPC_SetPos(p,Sites[0][0]+2.0,Sites[0][1],Sites[0][2]);
    Test(InteractionPick(p,kind,id,stamp) && kind==5 && id==bag,"Alt recognises the nearest dropped backpack");
    InteractionOpen(p);new q[150];format(q,sizeof q,"DELETE FROM world_traces WHERE id=%d;",bag);SQL(q);
    Test(!InteractionValid(p) && !TerminalChoose(p,0),"claimed or removed backpack cannot be taken through a stale menu");
    new peer=NPC_Create("ZS_InteractionProbe");Test(NPC_IsValid(peer),"interaction teammate native probe");
    if(NPC_IsValid(peer)) {
        NPC_Spawn(peer);Auth[peer]=true;Spawned[peer]=true;Generation[peer]++;DownUntil[peer]=gettime()+60;
        NPC_SetPos(p,CampPos[0][0]+7.0,CampPos[0][1]-6.0,CampPos[0][2]);NPC_SetPos(peer,CampPos[0][0]+7.5,CampPos[0][1]-6.0,CampPos[0][2]);
        Test(InteractionPick(p,kind,id,stamp) && kind==1 && id==peer,"fallen teammate takes priority over a camp service");
        new alternate=CreateVehicle(400,CampPos[0][0]+8.0,CampPos[0][1]-6.0,CampPos[0][2],0.0,1,1,-1);
        if(alternate!=INVALID_VEHICLE_ID) {
            VehicleID[alternate]=900003;VDead[alternate]=false;
            Test(InteractionOpen(p) && TerminalChoose(p,TerminalRows[p]-1) && TerminalPage[p]==TARGETS_PAGE &&
                TerminalChoose(p,0) && InteractionValid(p) && InteractionID[p]==alternate,
                "Alt chooses a nearby trunk even when a teammate has priority");
            VehicleID[alternate]++;Test(!InteractionValid(p),"alternate target selection validates stable native identity");
            VehicleID[alternate]=0;DestroyVehicle(alternate);TerminalClose(p);InteractionReset(p);
        } else Test(false,"alternate native vehicle fixture");
        InteractionOpen(p);Generation[peer]++;
        Test(!InteractionValid(p) && !TerminalChoose(p,0),"player generation prevents rescue of a replacement connection");
        Auth[peer]=false;Spawned[peer]=false;DownUntil[peer]=0;NPC_Destroy(peer);
    }
    InteractionReset(p);TerminalClose(p);NPC_SetPos(p,1400.0,-1400.0,13.3);
    new cmd[16];format(cmd,sizeof cmd,"/menu");CommandAt[p]=0;MenuRequestAt[p]=0;OnPlayerCommandText(p,cmd);
    Test(TerminalOpen[p],"M command bridge opens the terminal");
    new before=Revision[p];TerminalChoose(p,10);
    Test(Revision[p]==before+1,"first fast menu click is independent of the opener cooldown");
    CommandAt[p]=0;MenuRequestAt[p]=0;OnPlayerCommandText(p,cmd);MenuRequestAt[p]=0;OnPlayerCommandText(p,cmd);
    Test(!TerminalOpen[p],"second M command closes the terminal");
    SetPlayerVirtualWorld(p,12);Test(!InteractionPick(p,kind,id,stamp),"interaction excludes other virtual worlds");SetPlayerVirtualWorld(p,0);
}
