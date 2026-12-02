stock bool:BlackoutTestSelect(p,kind,id) {
    new target,targetID,stamp;
    if(!InteractionPick(p,target,targetID,stamp) || target!=kind || targetID!=id) return false;
    InteractionReset(p);
    InteractionKind[p]=target;InteractionID[p]=targetID;InteractionStamp[p]=stamp;
    return true;
}
stock BlackoutTestPrepare(p,v) {
    new regionCount[5];
    for(new s;s<sizeof BlackoutSites;s++) if(BlackoutReady[s]) regionCount[BlackoutSites[s][BRegion]]++;
    for(new r;r<5;r++) Test(regionCount[r]>=2,"each map region has at least two validated new destinations");
    Test(BlackoutReady[BLACKOUT_MILL] && BlackoutReady[BLACKOUT_TUNNEL],"forest mill and covered passage have verified coordinates");
    new Float:x=BlackoutSites[BLACKOUT_MILL][BX],Float:y=BlackoutSites[BLACKOUT_MILL][BY],Float:z=BlackoutZ[BLACKOUT_MILL]+0.9;
    FieldCarsPosition(v,x+4.4,y,z);
    NPC_SetPos(p,x,y,z);
    Test(LivingTestSeed(p,4,1) && BlackoutTestSelect(p,15,BLACKOUT_MILL) && BlackoutChange(p,4,BLACKOUT_MILL) &&
        BlackoutCargoSpace(v)==BLACKOUT_CARGO && !BlackoutChange(p,4,BLACKOUT_MILL),"generator fits once into an authorized stopped car with a durable cargo reservation");
    new wood=ItemQty(p,5);
    Test(BlackoutChange(p,8,BLACKOUT_MILL) && !BlackoutChange(p,8,BLACKOUT_MILL) && ItemQty(p,5)==wood+1,
        "regional stock is shared and cannot be looted twice in one window");
    NPC_SetPos(p,BlackoutPanel[1][0],BlackoutPanel[1][1],BlackoutPanel[1][2]);
    Test(BlackoutTestSelect(p,14,1) && !BlackoutChange(p,5,1) && BlackoutGenerator==1,
        "the panel requires the actual loaded vehicle nearby");
    FieldCarsPosition(v,BlackoutPanel[1][0]+14.0,BlackoutPanel[1][1],BlackoutPanel[1][2]);
    Test(SaveVehicle(v) && BlackoutChange(p,3,1) && !BlackoutLine(1,GRID_PERIMETER),"the perimeter switch is persisted independently");
    new bool:outdoor=true;
    for(new r;r<5;r++) for(new step;step<4;step++) if(BlackoutWeather(r,step)<0 || BlackoutWeather(r,step)>19) outdoor=false;
    Test(outdoor && BlackoutWeather(1,1)!=BlackoutWeather(3,1) && BlackoutNight(23) && !BlackoutNight(10),
        "the native weather and shared day-night input differ by region");
}
stock BlackoutTestRestore(account,v) {
    Test(BlackoutGenerator==1 && BlackoutHolder==account && BlackoutCargoSpace(v)==BLACKOUT_CARGO &&
        !BlackoutLine(1,GRID_PERIMETER), "the same generator cargo, driver account and isolated circuit survive restart");
    new p=NPC_Create("ZS_GridTest");
    if(!NPC_IsValid(p)) {Test(false,"native client for generator delivery");return 0;}
    NPC_Spawn(p);
    Account[p]=account;Auth[p]=true;Spawned[p]=true;
    if(!LoadCharacter(p)) {Test(false,"generator hauler save reloads");return 0;}
    NPC_SetPos(p,BlackoutPanel[1][0],BlackoutPanel[1][1],BlackoutPanel[1][2]);
    new Float:x,Float:y,Float:z;
    Test(GetVehiclePos(v,x,y,z) && floatabs(x-BlackoutPanel[1][0]-14.0)<0.1 && floatabs(y-BlackoutPanel[1][1])<0.1,
        "shutdown preserves the loaded truck's last real coordinates rather than a removed native's origin");
    Test(BlackoutTestSelect(p,14,1) && BlackoutChange(p,5,1) && BlackoutGenerator==2 && BlackoutCargoSpace(v)==0 &&
        BlackoutCircuit(1,GRID_MEDIC) && !BlackoutCircuit(1,GRID_PERIMETER) && IsValidObject(BlackoutCamp[1][1]) &&
        !IsValidObject(BlackoutCamp[1][3]), "delivery powers the selected circuits and releases the cargo reservation");
    new Float:saved=BaseFuel[1];
    Test(BlackoutFuelTick() && floatabs(saved-BaseFuel[1]-0.23)<0.02,"fuel use follows the enabled circuits");
    Auth[p]=false;Spawned[p]=false;NPC_Destroy(p);
    return 1;
}
