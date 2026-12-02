stock FieldCarsPosition(v,Float:x,Float:y,Float:z) {
    SetVehiclePos(v,x,y,z);SetVehicleZAngle(v,180.0);SetVehicleVelocity(v,0.0,0.0,0.0);
}
stock VisualFieldTest(v) {
    new rack=VMods[v][0],armor=VArmour[v];
    VMods[v][0]=1;VArmour[v]=1;
    Test(VisualCarUpdate(v) && IsValidObject(VisualCarObjects[v][0]) && IsValidObject(VisualCarObjects[v][1]),
        "roof and front workshop cosmetics create real attached native objects");
    new roof=VisualCarObjects[v][0],front=VisualCarObjects[v][1];
    VMods[v][0]=0;VArmour[v]=0;
    Test(VisualCarUpdate(v) && !IsValidObject(roof) && !IsValidObject(front),"removed fittings clean up the corresponding native objects");
    VMods[v][0]=rack;VArmour[v]=armor;
    VisualCarClear(v);
    VisualTravel(v,REGION_RURAL,300.0);
    new Float:dirty=VisualDirt[v],step=ClimateStep;
    ClimateStep=2;
    VisualTravel(v,REGION_LS,100.0);
    ClimateStep=step;
    Test(dirty>0.5 && VisualDirt[v]<dirty,"rough roads add visual grime and wet paved travel removes it");
    new output[90],count,Float:ground;
    format(output,sizeof output,"!ZSV!7;");
    Test(VisualSurface(-2201.0,-2350.0,ModTrackZ[0],ground) && VisualAdd(output,sizeof output,count,VFX_WET,-2201.0,-2350.0,ground,90.0,3.0) &&
        count==1 && strfind(output,"3,-22010,-23500,")>=0 &&
        !VisualAdd(output,sizeof output,count,VFX_SHADOW,3010.0,0.0,0.0,0.0,1.0),
        "the world effect packet projects onto valid terrain and rejects an out-of-map location");
    Test(InfectedSkin(0,REGION_LS,3)==70 && InfectedSkin(0,REGION_SF,3)==153 &&
        InfectedSkin(0,REGION_RURAL,3)==158 && InfectedSkin(1,REGION_LS,3)==68,
        "regional walker models preserve the recognizable special infected roles");
    return 1;
}
stock FieldCarsFixture() {
    new p=NPC_Create("ZS_FieldOwner"),peer=NPC_Create("ZS_FieldGuest");
    Test(NPC_IsValid(p) && NPC_IsValid(peer),"two native clients for vehicle operations");
    if(!NPC_IsValid(p) || !NPC_IsValid(peer)) return 0;
    NPC_Spawn(p);NPC_Spawn(peer);
    TestCharacter(p,"__fieldowner");TestCharacter(peer,"__fieldguest");
    Spawned[p]=true;Spawned[peer]=true;
    LivingTestSeed(p,8,1);LivingTestSeed(p,7,6);LivingTestSeed(p,6,6);
    new v=CarByID(1),donor=CarByID(2);
    Test(v!=INVALID_VEHICLE_ID && donor!=INVALID_VEHICLE_ID,"ordinary and donor probe cars spawned");
    if(v==INVALID_VEHICLE_ID || donor==INVALID_VEHICLE_ID) return 0;
    VLocked[v]=false;
    Test(FinishCarJob(p,v,3,VKeyEpoch[v],false) && FinishCarJob(p,v,2,VKeyEpoch[v],false),"field garage fixture turns a found car into owned transportation");
    Test(FieldRoleAssign(p,v,Account[peer],FIELD_DRIVE,false) && CanDriveCar(peer,v) && !CanUseCarTrunk(peer,v),
        "drive-only permission opens transport without trunk access");
    Test(FieldRoleAssign(p,v,Account[peer],FIELD_TRUNK,false) && !CanDriveCar(peer,v) && CanUseCarTrunk(peer,v),
        "cargo-only permission still cannot start the car");
    Test(!FieldRoleAssign(peer,v,Account[p],FIELD_BOTH,false),"a borrower cannot grant new vehicle rights");
    new capacity=VehicleCapacity(v),mileage=FieldRangeKm(v,VFieldBuild[v]);
    Test(FieldSetBuild(p,v,2,false) && VehicleCapacity(v)==capacity+12 && FieldRangeKm(v,2)<mileage,
        "cargo package persists a larger trunk and a shorter measured range");
    VLocked[donor]=false;VEngine[donor]=15.0;VBattery[donor]=71.0;VTyres[donor]=58.0;
    Test(FieldSalvage(p,donor,0,false) && !FieldSalvage(peer,donor,0,false) && VBattery[donor]==0.0 &&
        FieldSalvage(p,donor,1,false) && FieldSpareCount(p)==1 && VTyres[donor]==0.0,
        "battery and spare are removed from the donor atomically");
    UpdateVehicleDamageStatus(v,VEHICLE_PANEL_STATUS:0,VEHICLE_DOOR_STATUS:0,VEHICLE_LIGHT_STATUS:0,VEHICLE_TYRE_STATUS:3);
    Test(FieldRepair(p,v,1,false) && FieldSpareCount(p)==0 && Scalar("SELECT tyre_mask FROM vehicle_fieldwork WHERE vehicle_id=1;")==2,
        "one spare repairs one actual native tyre bit");
    VBattery[v]=0.0;
    Test(BatteryCar(p,v,false,false) && VBattery[v]==71.0,"the donor battery retains its original charge when installed");
    LivingTestSeed(p,6,1);LivingTestSeed(p,9,2);
    Test(FieldCraftSpare(p,false) && DropBag(p,false) && !FieldSpareCount(p) &&
        TakeTrace(p,Scalar("SELECT max(id) FROM world_traces WHERE kind=0;"),false) && FieldSpareCount(p)==1,
        "a crafted spare follows the dropped backpack and is recovered once");
    Test(LivingAddStock(1,7,8) && LivingAddStock(1,6,8) && LivingAddStock(1,4,2) &&
        FieldFleetCreate(p,1,false) && !FieldFleetCreate(peer,1,false) && LivingStock(1,7)==0 && LivingStock(1,6)==0 &&
        LivingStock(1,4)==0,"shared tow truck draws camp supplies exactly once");
    new truck=CarByID(CarFleetID[1]);
    Test(truck!=INVALID_VEHICLE_ID && VModel[truck]==525 && CanDriveCar(peer,truck),"open camp garage issues a real tow truck to the crew");
    if(truck==INVALID_VEHICLE_ID) return 0;
    Test(FieldFleetToggle(p,1,false) && !CanDriveCar(peer,truck) && FieldRoleAssign(p,truck,Account[peer],FIELD_DRIVE,false) &&
        CanDriveCar(peer,truck) && !CanUseCarTrunk(peer,truck),"restricted fleet validates scoped loans");
    Test(FieldRescueStart(p,0,false) && !FieldRescueStart(peer,0,false),"dock rescue creates one shared rare vehicle");
    new rare=CarByID(CarRescueID[0]);
    Test(rare!=INVALID_VEHICLE_ID && VEngine[rare]==0.0 && FieldRescueOpen(peer,0,false) && !FieldRescueOpen(p,0,false) &&
        CanDriveCar(peer,rare) && !CanDriveCar(p,rare),"recovered original key is exclusive and engine requires repairs");
    Test(NightStart(p,false) && NightTake(p,false) && NightMoveTrunk(p,v,true,false),"a real convoy crate is loaded before roadside recovery");
    FieldCarsPosition(truck,1400.0,-1400.0,13.5);FieldCarsPosition(v,1400.0,-1394.0,13.5);
    Test(FieldTowConnect(p,truck,v,0,false) && GetVehicleTrailer(truck)==v && NightTrunkSpace(v)==NIGHT_SPACE,
        "native towing attaches an actual vehicle with its convoy crate intact");
    if(VTowTarget[truck]) FieldTowRelease(truck);
    Test(!FieldIsTowing(v),"detaching saves the target and clears both sides of the tow link");
    NPC_SetPos(p,1400.0,-1394.0,13.5);
    FieldObserveOwned(p);
    FieldCarsPosition(v,1465.0,-1385.0,13.5);
    Test(SaveVehicle(v) && FieldLocateOwned(p,1) && floatabs(FieldWaypointPos[p][0]-1400.0)<0.2,
        "owner waypoint uses last sighting instead of exposing a silently moved car");
    WorkshopFieldTest(p,peer,v,donor,truck,rare);
    BlackoutTestPrepare(p,truck);
    VisualFieldTest(v);
    Auth[p]=false;Auth[peer]=false;Spawned[p]=false;Spawned[peer]=false;
    printf("FIELD CARS COMPLETE healthy=%d",_:Healthy);
    return 1;
}
stock FieldCarsRestart() {
    new p=MAX_PLAYERS-2,peer=MAX_PLAYERS-1;
    Account[p]=Scalar("SELECT id FROM accounts WHERE name='__fieldowner';");
    Account[peer]=Scalar("SELECT id FROM accounts WHERE name='__fieldguest';");
    Auth[p]=true;Auth[peer]=true;
    new v=CarByID(1),donor=CarByID(2),truck=CarByID(CarFleetID[1]),rare=CarByID(CarRescueID[0]);
    Test(v!=INVALID_VEHICLE_ID && donor!=INVALID_VEHICLE_ID && truck!=INVALID_VEHICLE_ID && rare!=INVALID_VEHICLE_ID,
        "all four stable vehicle identities resolve after restart");
    if(v!=INVALID_VEHICLE_ID && donor!=INVALID_VEHICLE_ID && truck!=INVALID_VEHICLE_ID && rare!=INVALID_VEHICLE_ID) {
        Test(CanDriveCar(p,v) && !CanDriveCar(peer,v) && CanUseCarTrunk(peer,v) && VFieldBuild[v]==2 &&
            NightTrunkSpace(v)==NIGHT_SPACE && VSeenTime[v]>0 && floatabs(VSeenPoint[v][0]-1400.0)<0.2,
            "owner, scoped key, cargo kit, convoy crate and sighting round trip");
        Test(VDonorMask[donor]==3 && VBattery[donor]==0.0 && VBattery[v]==71.0 && FieldSpareCount(p)==1,
            "donor resources, installed charge and spare stock round trip");
        Test(!CarFleetPublic[1] && CanDriveCar(peer,truck) && !CanUseCarTrunk(peer,truck) && !FieldIsTowing(truck),
            "camp garage preserves access and restores detached tow vehicles");
        Test(CanDriveCar(peer,rare) && !CanDriveCar(p,rare) && VEngine[rare]==0.0,
            "rare recovery key and broken engine remain after restart");
        new VEHICLE_PANEL_STATUS:panels,VEHICLE_DOOR_STATUS:doors,VEHICLE_LIGHT_STATUS:lights,VEHICLE_TYRE_STATUS:tyres;
        Test(GetVehicleDamageStatus(v,panels,doors,lights,tyres) && _:tyres==2,"remaining puncture restores to the real vehicle native");
        WorkshopFieldRestart(v,truck,rare);
        BlackoutTestRestore(Account[p],truck);
    }
    Auth[p]=false;Auth[peer]=false;
    printf("FIELD CARS RESTART COMPLETE healthy=%d",_:Healthy);
}
