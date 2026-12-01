stock MotorTest() {
    new p=MAX_PLAYERS-8,peer=MAX_PLAYERS-9,q[550];TestCharacter(p,"__motor");TestCharacter(peer,"__keymate");
    SQL("INSERT INTO vehicles(model,x,y,z,locked) VALUES(560,2510,-1680,13.5,1);");new stable=Scalar("SELECT last_insert_rowid();");
    format(q,sizeof q,"SELECT * FROM vehicles WHERE id=%d;",stable);new DBResult:r=DB_ExecuteQuery(Database,q);new v=CreateVehicle(560,2510,-1680,13.5,0,1,1,-1);LoadSpawnedCar(v,r);DB_FreeResultSet(r);
    Test(!HasCarKey(p,v) && !CarAccess(p,v) && !CanDriveCar(p,v),"free locked car cannot be driven or looted without keys");
    CampaignSeed(p,8,1);CampaignSeed(p,7,3);CampaignSeed(p,6,4);Test(CraftLockpick(p,false) && LockpickCount(p)==1,"lockpick crafted from parts and scrap");
    Test(ConsumeLockpick(p) && !ConsumeLockpick(p),"starting a break-in consumes exactly one lockpick");
    CarJob[p]=1;Hurt(p,1.0);Test(!CarJob[p] && !CanDriveCar(p,v),"damage cancels lock work without creating a key or access");
    CampaignSeed(p,7,3);CampaignSeed(p,6,4);Test(CraftLockpick(p,false) && ConsumeLockpick(p),"second attempt requires a new lockpick");
    Test(FinishCarJob(p,v,1,VKeyEpoch[v],false) && !VOwner[v] && !CanDriveCar(p,v),"breaking the lock only opens the door");
    Test(FinishCarJob(p,v,3,VKeyEpoch[v],false) && CanDriveCar(p,v) && !VOwner[v],"a separate ignition step grants temporary driving");
    new epoch=VKeyEpoch[v];Test(FinishCarJob(p,v,2,epoch,false) && VOwner[v]==Account[p] && HasCarKey(p,v),"repairing lock consumes materials and creates permanent owner key");
    Test(!FinishCarJob(peer,v,2,epoch,false) && VOwner[v]==Account[p] && !VehicleAction(peer,v,"claim"),"stale claim and legacy instant-claim path cannot steal owned car");
    CampaignSeed(p,6,1);
    Test(GiveCarKey(p,v,peer,false) && HasCarKey(peer,v),"issued friend key works while car is locked");
    HackStable[peer]=stable;HackEpoch[peer]=VKeyEpoch[v];HackUntil[peer]=gettime()+600;CampaignSeed(p,7,1);CampaignSeed(p,6,1);
    Test(RekeyCar(p,v,false) && !HasCarKey(peer,v) && !CanDriveCar(peer,v) && HasCarKey(p,v),"lock replacement invalidates old keys and hotwire together");
    Cash[p]=5000;Test(SavePlayer(p),"workshop budget checkpoint");new values[TUNE_FIELDS],parts[17];for(new i;i<TUNE_FIELDS;i++) values[i]=VTune[v][i];
    values[0]=3;values[1]=1;values[2]=2;for(new i=3;i<TUNE_FIELDS;i++) values[i]=1;
    for(new c=1000;c<=1193;c++) if(VehicleCanHaveComponent(560,c) && GetVehicleComponentType(c)==CARMODTYPE_WHEELS) {parts[7]=c;break;}
    Test(parts[7]>0 && ValidTuneDraft(v,values,parts),"model-compatible wheels and Sultan paintjob accepted");
    new bad[TUNE_FIELDS];for(new i;i<TUNE_FIELDS;i++) bad[i]=values[i];bad[0]=256;
    Test(!CommitTuning(p,v,bad,parts,VRevision[v],false) && Cash[p]==5000,"invalid tuning cannot spend funds");
    new clone=CreateVehicle(560,2510,-1680,13.5,0,1,1,-1);WVehicle[p]=v;WStable[p]=stable;WClone[p]=clone;ApplyTuneValues(clone,values,parts);new c1,c2;GetVehicleColours(v,c1,c2);
    Test(c1==1 && c2==1 && Cash[p]==5000,"preview clone cannot alter original car or spend cash");CancelWorkshop(p,false);
    new cost=TuneCost(v,values,parts),revision=VRevision[v];Test(CommitTuning(p,v,values,parts,revision,false) && Cash[p]==5000-cost,"confirmed tuning commits exact price once");
    Test(!CommitTuning(p,v,values,parts,revision,false) && Cash[p]==5000-cost,"stale purchase cannot be charged twice");GetVehicleColours(v,c1,c2);Test(c1==3 && c2==1 && GetVehicleComponentInSlot(v,CARMODTYPE_WHEELS)==parts[7],"actual vehicle natives apply saved colours and wheels");
    VFuel[v]=0.0;CampaignSeed(p,4,1);Test(VehicleAction(p,v,"refuel") && floatabs(VFuel[v]-20.0)<0.001,"larger tank changes fill percentage without creating free fuel");
    CampaignSeed(p,0,2);Test(Transfer(p,true,v,0,1,false),"owned keyed car accepts persistent cargo");VOdometer[v]=1.234;
    Test(GarageStore(p,v,false) && CarByID(stable)==INVALID_VEHICLE_ID,"garage storage removes world instance only");Test(GarageGet(p,stable,false) && !GarageGet(p,stable,false),"garage retrieval creates exactly one instance");v=CarByID(stable);
    Test(VTune[v][0]==3 && VParts[v][7]==parts[7] && floatabs(VOdometer[v]-1.234)<0.0001,"garage retrieval restores tuning and mileage");
    VDead[v]=true;VHealth[v]=0;Test(SaveVehicle(v),"wreck records destroyed state without deleting vehicle");DestroyVehicle(v);VehicleID[v]=0;
    CampaignSeed(p,7,4);CampaignSeed(p,6,4);CampaignSeed(p,4,1);Test(GarageRecover(p,stable,false) && !GarageRecover(p,stable,false),"wreck recovery charges resources only once");
    Test(GarageGet(p,stable,false),"recovered owned wreck returns from garage");v=CarByID(stable);Test(VTune[v][0]==3 && VParts[v][7]==parts[7] && VOwner[v]==Account[p] && HasCarKey(p,v),"recovery retains owner, keys and tuning");
    format(q,sizeof q,"SELECT qty FROM vehicle_cargo WHERE vehicle_id=%d AND item=0;",stable);Test(Scalar(q)==1,"recovery retains trunk cargo");
    SaleStable[peer]=stable;SaleSeller[peer]=Account[p];SaleEpoch[peer]=VKeyEpoch[v];SalePrice[peer]=50;SaleUntil[peer]=gettime()+60;new before=Cash[p];
    Test(AcceptCar(peer,false) && VOwner[v]==Account[peer] && Cash[p]==before+50 && Cash[peer]==450 && !HasCarKey(p,v) && HasCarKey(peer,v),"accepted sale transfers ownership, cash and key epoch atomically");
    Test(!AcceptCar(peer,false) && Cash[peer]==450,"sale cannot be replayed");
    CampaignSeed(p,7,1);CampaignSeed(p,6,2);Test(CraftLockpick(p,false) && LockpickCount(p)==1,"post-sale lockpick craft");
    Test(DropBag(p,false) && LockpickCount(p)==0,"dropping bag moves lockpicks out of inventory");
    new bag=Scalar("SELECT max(id) FROM world_traces WHERE kind=0;");Test(TakeTrace(p,bag,false) && LockpickCount(p)==1 && !TakeTrace(peer,bag,false),"bag pickup restores lockpicks exactly once");
    format(q,sizeof q,"INSERT OR REPLACE INTO world_state(key,value) VALUES('test_motor_vehiclecount','%d');",Scalar("SELECT count(*) FROM vehicles WHERE model IN(560,562,565,567,575,536,534,559,561);"));SQL(q);Auth[p]=false;Auth[peer]=false;
}
stock MotorRestartTest() {
    new p=MAX_PLAYERS-9;Account[p]=Scalar("SELECT id FROM accounts WHERE name='__keymate';");Auth[p]=true;Test(LoadCharacter(p) && Cash[p]==450,"buyer money and account persist after restart");
    new q[300];format(q,sizeof q,"SELECT id FROM vehicles WHERE owner_id=%d AND model=560;",Account[p]);new stable=Scalar(q),v=CarByID(stable);
    Test(Scalar("SELECT count(*) FROM vehicles WHERE model IN(560,562,565,567,575,536,534,559,561);")==Scalar("SELECT CAST(value AS INTEGER) FROM world_state WHERE key='test_motor_vehiclecount';"),"tunable abandoned lots are not duplicated on restart");
    Test(Scalar("SELECT count(*) FROM world_traces WHERE kind=0 AND owner_id=(SELECT id FROM accounts WHERE name='__motor') AND claimed_by IS NOT NULL;")==1,"lockpick backpack stays claimed after restart");
    Test(stable>0 && v!=INVALID_VEHICLE_ID && HasCarKey(p,v),"permanent vehicle owner and key survive restart");
    Test(VTune[v][0]==3 && VTune[v][3]==1 && VParts[v][7]>0 && floatabs(VOdometer[v]-1.234)<0.001,"visual and mechanical tuning survive restart");Auth[p]=false;
}
