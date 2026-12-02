stock WorkshopFixturePart(p,kind,condition) {
    if(!BeginPlayer(p)) return 0;
    if(!ModStageStock(p,kind,condition)) return Rollback();
    new id=Scalar("SELECT last_insert_rowid();");
    return CommitPlayer(p,"workshop_fixture_part") ? id:0;
}
stock WorkshopFixtureApply(p,v) {
    return CommitTuning(p,v,VTune[v],VParts[v],VRevision[v],false,true);
}
stock WorkshopFieldTest(p,peer,v,donor,tow,rare) {
    new muffler=WorkshopFixturePart(p,PART_MUFFLER,780),tank=WorkshopFixturePart(p,PART_TANK,1000),
        tug=WorkshopFixturePart(p,PART_TORQUE,975),winch=WorkshopFixturePart(p,PART_WINCH,1000);
    Test(muffler>0 && tank>0 && tug>0 && winch>0 && !ModFits(v,PART_TORQUE) && ModFits(tow,PART_TORQUE),
        "unique stock parts are classified by compatible vehicle families");
    ModResetDraft(p,v);WModDraft[p][MOD_EXHAUST]=muffler;
    new revision=VRevision[v],noise=FieldNoiseRadius(v),m[E_MOD_METRIC];
    Test(ModDraft(p,v,m) && m[M_NOISE]<noise && VModID[v][MOD_EXHAUST]==0 && ModPreset(p,v,0,true),
        "draft compares quieter equipment and saves a named profile without altering the original");
    Test(WorkshopFixtureApply(p,v) && VRevision[v]==revision+1 && VModID[v][MOD_EXHAUST]==muffler &&
        FieldNoiseRadius(v)<noise && NightTrunkSpace(v)==NIGHT_SPACE,
        "one transaction fits the scouting exhaust while retaining the convoy load");
    new q[290];
    format(q,sizeof q,"INSERT INTO vehicle_cargo VALUES(%d,0,%d);",VehicleID[v],VehicleCapacity(v)-NIGHT_SPACE);
    Test(SQL(q),"full loaded trunk fixture");
    ModResetDraft(p,v);WModDraft[p][MOD_TANK]=tank;revision=VRevision[v];
    Test(!ModProjectFits(p,v) && !WorkshopFixtureApply(p,v) && VRevision[v]==revision && VModID[v][MOD_TANK]==0,
        "a tank that displaces the convoy box is rejected atomically");
    format(q,sizeof q,"DELETE FROM vehicle_cargo WHERE vehicle_id=%d AND item=0;",VehicleID[v]);
    Test(SQL(q),"temporary trunk filler removed");
    ModDamage(v,MOD_EXHAUST,130,3);
    Test(SaveVehicle(v),"wear is saved with the vehicle checkpoint");
    ModResetDraft(p,v);WModDraft[p][MOD_EXHAUST]=0;
    Test(WorkshopFixtureApply(p,v) && VModID[v][MOD_EXHAUST]==0,"removing a used part returns the same instance to storage");
    format(q,sizeof q,"SELECT condition FROM workshop_parts WHERE id=%d;",muffler);
    Test(Scalar(q)==650 && ModPreset(p,v,0,false) && WModDraft[p][MOD_EXHAUST]==muffler && WorkshopFixtureApply(p,v) &&
        VModHealth[v][MOD_EXHAUST]==650 && VModCause[v][MOD_EXHAUST]==3,
        "reloading a named profile reinstalls the exact worn part and its damage history");
    new before=ModStockCount(p),other=ModStockCount(peer);
    Test(ModSalvage(p,donor,false) && !ModSalvage(p,donor,false) && ModStockCount(p)==before+1,
        "a donor grants one used tuning part to the workshop stock");
    new salvaged=Scalar("SELECT max(id) FROM workshop_parts;");
    Test(ModGive(p,peer,salvaged,false) && !ModGive(p,peer,salvaged,false) && ModStockCount(peer)==other+1,
        "trade transfers an individual stored part once");
    LivingTestSeed(p,7,3);LivingTestSeed(p,6,3);
    Test(ModFabricate(p,PART_ROAD,false) && ItemQty(p,7)==1 && ItemQty(p,6)==1,
        "fabrication consumes the exact advertised materials");
    Test(ModStageStock(p,PART_ROAD,450),"restoration fixture seeds a worn stock item");
    new restore=Scalar("SELECT max(id) FROM workshop_parts;");
    format(q,sizeof q,"SELECT condition FROM workshop_parts WHERE id=%d;",restore);
    Test(ModRestore(p,restore,false) && Scalar(q)==750 && !ItemQty(p,7) && !ItemQty(p,6),
        "stock restoration raises condition by 30 percent and consumes materials");
    ModResetDraft(p,tow);WModDraft[p][MOD_ENGINE]=tug;WModDraft[p][MOD_KIT]=winch;
    Test(WorkshopFixtureApply(p,tow) && ModPull(tow)>1.1 && ModWinch(tow),
        "the camp manager fits a traction motor and winch to the real shared tow truck");
    new springs=WorkshopFixturePart(peer,PART_CARGO_SPRING,920),ties=WorkshopFixturePart(peer,PART_TIE,850);
    LivingTestSeed(peer,8,1);LivingTestSeed(peer,7,3);LivingTestSeed(peer,6,3);
    Test(FinishCarJob(peer,rare,2,VKeyEpoch[rare],false),"convoy guest establishes permanent ownership of the recovered freight truck");
    ModResetDraft(peer,rare);WModDraft[peer][MOD_SPRINGS]=springs;WModDraft[peer][MOD_KIT]=ties;
    Test(ModPreset(peer,rare,1,true) && WorkshopFixtureApply(peer,rare) && ModCargo(rare)==-2 &&
        ModSpringFactor(rare)>1.3 && ModCargoWear(rare)<1.0,"convoy profile combines cargo springs and crate fittings with a capacity tradeoff");
    ModTravel(rare,145.0,true,true,22);
    Test(VModHealth[rare][MOD_SPRINGS]<920 && VModCause[rare][MOD_SPRINGS]==1 && SaveVehicle(rare),
        "rough loaded travel records module-specific wear");
    Test(ModTrackReady && ModTrialSelect(p,0) && ModTrialOwnedMark(p),"trial course is ground-validated and creates an actual route checkpoint");
    Test(ModTrialRecord(p,v,0,68,5.8,8,98) && ModTrialRecord(p,v,0,61,4.1,8,98) &&
        Scalar("SELECT count(*) FROM workshop_trials WHERE vehicle=1 AND course=0;")==2,
        "garage retains both timed results for comparison under the same load");
    new Float:x,Float:y,Float:z,Float:tx,Float:ty,Float:tz;
    GetVehiclePos(v,x,y,z);GetVehiclePos(tow,tx,ty,tz);
    FieldCarsPosition(tow,ModTrackXY[0][0],ModTrackXY[0][1],ModTrackZ[0]);
    FieldCarsPosition(v,ModTrackXY[0][0]+5.0,ModTrackXY[0][1],ModTrackZ[0]);
    Test(FieldTowConnect(p,tow,v,0,false) && NPC_PutInVehicle(p,tow,0) && ModTrialSelect(p,1),
        "an NPC driver selects the real towing course with a crate in the coupled car");
    for(new step;step<MOD_TRACK_STAGES;step++) {
        FieldCarsPosition(tow,ModTrackXY[step][0],ModTrackXY[step][1],ModTrackZ[step]);
        if(TrialStage[p]==step) ModTrialEnter(p);
    }
    NPC_RemoveFromVehicle(p);
    FieldTowRelease(tow);
    FieldCarsPosition(tow,tx,ty,tz);FieldCarsPosition(v,x,y,z);
    Test(Scalar("SELECT count(*) FROM workshop_trials WHERE course=1;")==1 && NightTrunkSpace(v)==NIGHT_SPACE &&
        SaveVehicle(tow) && SaveVehicle(v),"timed tow course finishes through all checkpoints without displacing the convoy crate");
    FieldWaypointClear(p);ModTrialReset(p);
    return 1;
}
stock WorkshopFieldRestart(v,tow,rare) {
    Test(VModKind[v][MOD_EXHAUST]==PART_MUFFLER && VModHealth[v][MOD_EXHAUST]==650 && VModCause[v][MOD_EXHAUST]==3 &&
        ModPull(tow)>1.1 && ModWinch(tow) && ModCargo(rare)==-2 && VModHealth[rare][MOD_SPRINGS]<920,
        "all three convoy configurations and their real wear survive a process restart");
    Test(Scalar("SELECT seconds FROM workshop_trials WHERE vehicle=1 AND course=0 AND entry=0;")==61 &&
        Scalar("SELECT seconds FROM workshop_trials WHERE vehicle=1 AND course=0 AND entry=1;")==68 &&
        Scalar("SELECT count(*) FROM workshop_presets;")==20,
        "saved profiles and both comparable runs round trip");
}
