// Workshop stock contains individual parts. Fitting a part changes its location.
#define MOD_SLOTS 10
#define MOD_STOCK 32
#define MOD_CAR 1
#define MOD_UTILITY 2
#define MOD_TRUCK 4
#define MOD_ALL 7
enum { MOD_ENGINE, MOD_COOLING, MOD_TYRES, MOD_SPRINGS, MOD_BODY, MOD_TANK, MOD_POWER, MOD_KIT, MOD_LIGHT, MOD_EXHAUST };
enum {
    PART_TORQUE,PART_ECO,PART_RAD,PART_HIGHFLOW,PART_ROAD,PART_DIRT,PART_FREIGHT,
    PART_CARGO_SPRING,PART_ROAD_SPRING,PART_FRONT,PART_SKID,PART_TANK,
    PART_BATTERY,PART_CHARGER,PART_WINCH,PART_TIE,PART_MEDIC,PART_RACK,
    PART_LIGHT,PART_MUFFLER,PART_SERVICE
};
enum E_PART {
    PartName[96],PartSlot,PartFamily,PartRegion,PartMass,PartCargo,PartScrap,PartCost
};
new const PartCatalogue[][E_PART]={
    {"Тяговый мотор",MOD_ENGINE,MOD_UTILITY|MOD_TRUCK,REGION_SF,34,0,4,5},
    {"Экономичный мотор",MOD_ENGINE,MOD_CAR|MOD_UTILITY,REGION_LS,5,0,3,4},
    {"Защищённый радиатор",MOD_COOLING,MOD_ALL,REGION_DESERT,13,0,2,3},
    {"Радиатор повышенного потока",MOD_COOLING,MOD_UTILITY|MOD_TRUCK,REGION_DESERT,18,0,3,4},
    {"Дорожные шины",MOD_TYRES,MOD_ALL,REGION_LS,4,0,2,2},
    {"Внедорожные шины",MOD_TYRES,MOD_UTILITY|MOD_TRUCK,REGION_RURAL,15,0,3,3},
    {"Грузовые шины",MOD_TYRES,MOD_TRUCK,REGION_SF,23,0,3,4},
    {"Грузовые пружины",MOD_SPRINGS,MOD_UTILITY|MOD_TRUCK,REGION_SF,24,0,3,4},
    {"Дорожные пружины",MOD_SPRINGS,MOD_CAR|MOD_UTILITY,REGION_LV,8,0,2,3},
    {"Защитный передний бампер",MOD_BODY,MOD_ALL,REGION_LV,35,0,4,3},
    {"Защита днища",MOD_BODY,MOD_UTILITY|MOD_TRUCK,REGION_RURAL,29,0,3,3},
    {"Увеличенный бак",MOD_TANK,MOD_ALL,REGION_DESERT,19,-2,3,4},
    {"Запасная батарея",MOD_POWER,MOD_ALL,REGION_LV,14,-1,2,3},
    {"Выездной зарядник",MOD_POWER,MOD_UTILITY|MOD_TRUCK,REGION_LV,17,-2,3,4},
    {"Лебёдка",MOD_KIT,MOD_UTILITY|MOD_TRUCK,REGION_SF,28,-3,5,4},
    {"Крепления груза",MOD_KIT,MOD_UTILITY|MOD_TRUCK,REGION_SF,13,-2,2,3},
    {"Крепление для носилок",MOD_KIT,MOD_UTILITY|MOD_TRUCK,REGION_LS,35,-4,3,4},
    {"Багажные полки",MOD_KIT,MOD_UTILITY|MOD_TRUCK,REGION_SF,22,9,3,3},
    {"Экспедиционные фары",MOD_LIGHT,MOD_ALL,REGION_DESERT,9,0,2,3},
    {"Тихий выхлоп",MOD_EXHAUST,MOD_ALL,REGION_LS,11,0,2,3},
    {"Полевой набор механика",MOD_KIT,MOD_UTILITY|MOD_TRUCK,REGION_RURAL,27,-3,4,4}
};
new const ModSlotNames[][]={"Двигатель","Охлаждение","Шины","Подвеска","Защита кузова","Бак","Электрика","Оборудование","Фары","Выхлоп"};
new VModID[MAX_VEHICLES][MOD_SLOTS],VModKind[MAX_VEHICLES][MOD_SLOTS],VModHealth[MAX_VEHICLES][MOD_SLOTS],VModSaved[MAX_VEHICLES][MOD_SLOTS],VModCause[MAX_VEHICLES][MOD_SLOTS];
new Float:VModTravel[MAX_VEHICLES];
new WModDraft[MAX_PLAYERS][MOD_SLOTS],WModFound[MAX_PLAYERS];
enum E_MOD_METRIC { M_MASS, M_CARGO, M_NOISE, M_PULL, M_FUEL, M_ARMOUR, M_TYRE, M_SPRING };
stock ModFamily(model) {
    switch(model) {
        case 403,406,407,408,414,427,428,431,433,443,455,456,498,499,514,515,524,525,528,578:return MOD_TRUCK;
        case 400,404,413,416,418,422,440,459,470,478,482,483,489,490,495,500,505,508,543,554,579,582,596,597,598,599,605:return MOD_UTILITY;
    }
    return SupportedTuneModel(model) ? MOD_CAR:0;
}
stock bool:ModFits(v,kind) {
    return kind>=0 && kind<sizeof PartCatalogue && (PartCatalogue[kind][PartFamily] & ModFamily(VModel[v]))!=0;
}
stock bool:ModLoad(v) {
    for(new i;i<MOD_SLOTS;i++) {VModID[v][i]=0;VModKind[v][i]=-1;VModHealth[v][i]=0;VModSaved[v][i]=0;VModCause[v][i]=0;}
    VModTravel[v]=0.0;
    new q[180];format(q,sizeof q,"SELECT id,kind,slot,condition,cause FROM workshop_parts WHERE vehicle=%d;",VehicleID[v]);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r) return false;
    for(new i,n=DB_GetRowCount(r);i<n;i++) {
        new k=DB_GetFieldInt(r,1),s=DB_GetFieldInt(r,2);
        if(ModFits(v,k) && s==PartCatalogue[k][PartSlot]) {
            VModID[v][s]=DB_GetFieldInt(r,0);VModKind[v][s]=k;
            VModHealth[v][s]=DB_GetFieldInt(r,3);VModSaved[v][s]=VModHealth[v][s];VModCause[v][s]=DB_GetFieldInt(r,4);
        }
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);return true;
}
stock bool:ModRead(p,v,part,slot,&kind,&condition) {
    for(new i;i<MOD_SLOTS;i++) if(VModID[v][i]==part && part>0) {
        if(i!=slot) return false;
        kind=VModKind[v][i];condition=VModHealth[v][i];return ModFits(v,kind);
    }
    new q[270];format(q,sizeof q,"SELECT kind,condition FROM workshop_parts WHERE id=%d AND account=%d AND slot=%d;",part,Account[p],slot);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r || !DB_GetRowCount(r)) {if(r) DB_FreeResultSet(r);return false;}
    kind=DB_GetFieldInt(r,0);condition=DB_GetFieldInt(r,1);DB_FreeResultSet(r);
    return ModFits(v,kind);
}
stock ModMetrics(v,const kinds[],const condition[],out[E_MOD_METRIC]) {
    out[M_MASS]=0;out[M_CARGO]=0;out[M_NOISE]=1000;out[M_PULL]=100;out[M_FUEL]=100;
    out[M_ARMOUR]=0;out[M_TYRE]=100;out[M_SPRING]=100;
    for(new slot;slot<MOD_SLOTS;slot++) {
        new item=kinds[slot];
        if(item<0 || !ModFits(v,item)) continue;
        out[M_MASS]+=PartCatalogue[item][PartMass];
        // Installed equipment occupies space even when damaged. A failed rack
        // keeps its static volume until manually unloaded and removed.
        out[M_CARGO]+=PartCatalogue[item][PartCargo];
        new health=condition[slot];
        if(health<=0) continue;
        switch(item) {
            case PART_TORQUE: {out[M_PULL]+=25*health/1000;out[M_FUEL]+=14*health/1000;}
            case PART_ECO:out[M_FUEL]-=13*health/1000;
            case PART_ROAD:out[M_TYRE]+=12*health/1000;
            case PART_DIRT:out[M_TYRE]+=48*health/1000;
            case PART_FREIGHT:out[M_TYRE]+=35*health/1000;
            case PART_CARGO_SPRING:out[M_SPRING]+=45*health/1000;
            case PART_ROAD_SPRING:out[M_SPRING]+=24*health/1000;
            case PART_FRONT:out[M_ARMOUR]+=20*health/1000;
            case PART_SKID:out[M_ARMOUR]+=13*health/1000;
            case PART_TANK:out[M_FUEL]-=20*health/1000;
            case PART_MUFFLER:out[M_NOISE]=62-27*health/1000;
        }
    }
    out[M_FUEL]+=out[M_MASS]/18;out[M_PULL]-=out[M_MASS]/11;
    return 1;
}
stock ModCurrent(v,out[E_MOD_METRIC]) {return ModMetrics(v,VModKind[v],VModHealth[v],out);}
stock bool:ModDraft(p,v,out[E_MOD_METRIC]) {
    new kinds[MOD_SLOTS],condition[MOD_SLOTS];
    for(new i;i<MOD_SLOTS;i++) {
        kinds[i]=-1;
        if(WModDraft[p][i] && !ModRead(p,v,WModDraft[p][i],i,kinds[i],condition[i])) return false;
    }
    ModMetrics(v,kinds,condition,out);return true;
}
stock ModCargo(v) {
    new id=VModKind[v][MOD_TANK],kit=VModKind[v][MOD_KIT],power=VModKind[v][MOD_POWER];
    return (id<0?0:PartCatalogue[id][PartCargo])+(kit<0?0:PartCatalogue[kit][PartCargo])+(power<0?0:PartCatalogue[power][PartCargo]);
}
stock Float:ModFuel(v) {new m[E_MOD_METRIC];ModCurrent(v,m);return float(m[M_FUEL])/100.0;}
stock ModNoise(v,base) {
    if(VModKind[v][MOD_EXHAUST]==PART_MUFFLER && VModHealth[v][MOD_EXHAUST]>0) {
        new radius=62-27*VModHealth[v][MOD_EXHAUST]/1000;
        return base<radius?base:radius;
    }
    return base;
}
stock Float:ModPull(v) {new m[E_MOD_METRIC];ModCurrent(v,m);return float(m[M_PULL])/100.0;}
stock bool:ModEquipped(v,kind) {
    new slot=PartCatalogue[kind][PartSlot];
    return VModKind[v][slot]==kind && VModHealth[v][slot]>0;
}
stock bool:ModWinch(v) {return ModEquipped(v,PART_WINCH);}
stock bool:ModMedic(v) {return ModEquipped(v,PART_MEDIC);}
stock bool:ModCharger(v) {return ModEquipped(v,PART_CHARGER) || ModEquipped(v,PART_SERVICE);}
stock ModDamage(v,slot,wear,cause=0) {
    if(!VModID[v][slot] || VModHealth[v][slot]<=0 || wear<=0) return 0;
    VModHealth[v][slot]-=wear;VModCause[v][slot]=cause;
    if(VModHealth[v][slot]<0) VModHealth[v][slot]=0;
    return 1;
}
stock ModTravel(v,Float:distance,bool:rough,bool:tow,load) {
    if(distance<=0.0) return 0;
    VModTravel[v]+=distance;
    if(VModTravel[v]<140.0) return 0;
    VModTravel[v]-=140.0;
    if(rough) {
        ModDamage(v,MOD_TYRES,ModEquipped(v,PART_DIRT)?1:3,1);
        ModDamage(v,MOD_SPRINGS,load>15?3:1,1);
        if(ModEquipped(v,PART_SKID)) ModDamage(v,MOD_BODY,1,1);
    }
    if(tow || load>22) {
        ModDamage(v,MOD_ENGINE,tow?3:1,2);
        ModDamage(v,MOD_COOLING,2,2);
        if(tow) ModDamage(v,MOD_KIT,2,2);
    }
    return 1;
}
stock ModImpact(v,Float:loss) {
    if(loss<18.0 || loss>650.0) return 0;
    new damage=floatround(loss*0.35);
    ModDamage(v,MOD_BODY,damage,3);
    new VEHICLE_PANEL_STATUS:panels,VEHICLE_DOOR_STATUS:doors,VEHICLE_LIGHT_STATUS:lights,VEHICLE_TYRE_STATUS:tyres;
    if(GetVehicleDamageStatus(v,panels,doors,lights,tyres) && (((_:panels >>> 20) & 15) || (_:doors & 6))) {
        ModDamage(v,MOD_COOLING,ModEquipped(v,PART_FRONT)?damage/3:damage,3);
        ModDamage(v,MOD_LIGHT,damage/3,3);
    }
    return 1;
}
stock bool:ModCheckpoint(v) {
    new q[220];
    for(new s;s<MOD_SLOTS;s++) if(VModID[v][s] && VModHealth[v][s]!=VModSaved[v][s]) {
        format(q,sizeof q,"UPDATE workshop_parts SET condition=%d,cause=%d WHERE id=%d AND vehicle=%d;",VModHealth[v][s],VModCause[v][s],VModID[v][s],VehicleID[v]);
        if(!SQL(q)) return false;
    }
    return true;
}
stock ModMarkSaved(v) {
    for(new i;i<MOD_SLOTS;i++) VModSaved[v][i]=VModHealth[v][i];
}
stock ModStockCount(p) {
    new q[135];format(q,sizeof q,"SELECT count(*) FROM workshop_parts WHERE account=%d;",Account[p]);
    return Scalar(q);
}
stock bool:ModStageStock(p,kind,condition) {
    if(kind<0 || kind>=sizeof PartCatalogue) return false;
    new q[210];format(q,sizeof q,"INSERT INTO workshop_parts(kind,slot,condition,account) VALUES(%d,%d,%d,%d);",kind,PartCatalogue[kind][PartSlot],condition,Account[p]);
    return SQL(q);
}
stock bool:ModProjectFits(p,v) {
    new m[E_MOD_METRIC],q[200];
    if(!ModDraft(p,v,m)) return false;
    format(q,sizeof q,"SELECT COALESCE(sum(qty),0) FROM vehicle_cargo WHERE vehicle_id=%d;",VehicleID[v]);
    return Scalar(q)+WorldCargoSpace(v)<=VehicleCapacity(v)-ModCargo(v)+m[M_CARGO];
}
stock bool:ModStageDraft(p,v) {
    if(!ModProjectFits(p,v)) return false;
    new q[320],delta;
    for(new s;s<MOD_SLOTS;s++) if(WModDraft[p][s]!=VModID[v][s]) delta+=(VModID[v][s]>0?1:0)-(WModDraft[p][s]>0?1:0);
    if(ModStockCount(p)+delta>MOD_STOCK) return false;
    for(new s;s<MOD_SLOTS;s++) if(WModDraft[p][s]!=VModID[v][s] && VModID[v][s]) {
        format(q,sizeof q,"UPDATE workshop_parts SET vehicle=NULL,account=%d WHERE id=%d AND vehicle=%d;",Account[p],VModID[v][s],VehicleID[v]);
        if(!SQL(q) || Scalar("SELECT changes();")!=1) return false;
    }
    for(new s;s<MOD_SLOTS;s++) if(WModDraft[p][s]!=VModID[v][s] && WModDraft[p][s]) {
        format(q,sizeof q,"UPDATE workshop_parts SET vehicle=%d,account=NULL WHERE id=%d AND account=%d AND slot=%d;",VehicleID[v],WModDraft[p][s],Account[p],s);
        if(!SQL(q) || Scalar("SELECT changes();")!=1) return false;
    }
    return true;
}

stock bool:ModStageFinding(p,site) {
    WModFound[p]=0;
    if(ModStockCount(p)>=MOD_STOCK || random(3)!=0) return true;
    new region=RegionAt(WorldLocation[site][0],WorldLocation[site][1]),kinds[sizeof PartCatalogue],n;
    for(new k;k<sizeof PartCatalogue;k++) if(PartCatalogue[k][PartRegion]==region) kinds[n++]=k;
    if(!n) return true;
    new kind=kinds[random(n)];
    if(!ModStageStock(p,kind,420+random(420))) return false;
    WModFound[p]=kind+1;
    return true;
}
stock bool:ModSalvage(p,v,bool:place=true) {
    if(!CarStopped(v) || !FieldIsDonor(v) || FieldIsTowing(v) || VehicleInWorkshop(v) ||
        DownUntil[p] || (place && !CarJobNear(p,v)) || !BeginPlayer(p)) return false;
    if(ItemQty(p,8)<1 || ModStockCount(p)>=MOD_STOCK) return Rollback();
    new candidates[sizeof PartCatalogue],n,q[210];
    for(new k;k<sizeof PartCatalogue;k++) if(ModFits(v,k)) candidates[n++]=k;
    if(!n) return Rollback();
    format(q,sizeof q,"INSERT OR IGNORE INTO workshop_salvage VALUES(%d);",VehicleID[v]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || !ModStageStock(p,candidates[random(n)],250+random(300)) ||
        !CommitPlayer(p,"workshop_donor_part")) return Rollback();
    return true;
}
stock bool:ModFabricate(p,kind,bool:place=true) {
    if(kind<0 || kind>=sizeof PartCatalogue || DownUntil[p] ||
        (place && (!WVehicle[p] || GridOff || !WorkshopPower(WBase[p]) || !ModFits(WVehicle[p],kind))) || !BeginPlayer(p)) return false;
    if(ItemQty(p,8)<1 || ModStockCount(p)>=MOD_STOCK ||
        !Spend(p,7,PartCatalogue[kind][PartCost]) || !Spend(p,6,PartCatalogue[kind][PartScrap]) ||
        !ModStageStock(p,kind,1000) || !CommitPlayer(p,"workshop_fabricate")) return Rollback();
    return true;
}
stock bool:ModRestore(p,part,bool:place=true) {
    if(part<=0 || DownUntil[p] || (place && (!WVehicle[p] || GridOff || !WorkshopPower(WBase[p]))) || !BeginPlayer(p)) return false;
    new q[290];format(q,sizeof q,"UPDATE workshop_parts SET condition=MIN(1000,condition+300),cause=0 WHERE id=%d AND account=%d AND condition<1000;",part,Account[p]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || ItemQty(p,8)<1 || !Spend(p,7,1) || !Spend(p,6,1) ||
        !CommitPlayer(p,"workshop_restore")) return Rollback();
    return true;
}
stock bool:ModGive(p,peer,part,bool:place=true) {
    if(peer<0 || peer>=MAX_PLAYERS || peer==p || !Auth[peer] || DownUntil[p] || part<=0 ||
        (place && !TeamNear(p,peer,5.0)) || !BeginPlayer(p)) return false;
    if(ModStockCount(peer)>=MOD_STOCK) return Rollback();
    new q[325];format(q,sizeof q,"UPDATE workshop_parts SET account=%d WHERE id=%d AND account=%d AND vehicle IS NULL;",Account[peer],part,Account[p]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1 || !CommitPlayer(p,"workshop_give")) return Rollback();
    return true;
}
stock bool:ModPreset(p,v,profile,bool:save) {
    if(profile<0 || profile>1 || !FieldCanManage(p,v)) return false;
    new q[290];
    if(save) {
        new metrics[E_MOD_METRIC];
        if(!ModDraft(p,v,metrics) || !BeginPlayer(p)) return false;
        for(new s;s<MOD_SLOTS;s++) {
            new part[20]="NULL";
            if(WModDraft[p][s]) format(part,sizeof part,"%d",WModDraft[p][s]);
            format(q,sizeof q,"INSERT INTO workshop_presets VALUES(%d,%d,%d,%s) ON CONFLICT(vehicle,profile,slot) DO UPDATE SET part=excluded.part;",VehicleID[v],profile,s,part);
            if(!SQL(q)) return Rollback();
        }
        return CommitPlayer(p,"workshop_profile_saved");
    }
    format(q,sizeof q,"SELECT slot,part FROM workshop_presets WHERE vehicle=%d AND profile=%d ORDER BY slot;",VehicleID[v],profile);
    new DBResult:r=DB_ExecuteQuery(Database,q),draft[MOD_SLOTS];
    if(!r || DB_GetRowCount(r)!=MOD_SLOTS) {if(r) DB_FreeResultSet(r);return false;}
    for(new i;i<MOD_SLOTS;i++) {
        new slot=DB_GetFieldInt(r,0),part=DB_GetFieldInt(r,1),kind,wear;
        if(part && !ModRead(p,v,part,slot,kind,wear)) {DB_FreeResultSet(r);return false;}
        draft[slot]=part;
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    for(new s;s<MOD_SLOTS;s++) WModDraft[p][s]=draft[s];
    return true;
}
stock Float:ModTankFill(v) {
    return ModEquipped(v,PART_TANK) ? 1.0-0.20*float(VModHealth[v][MOD_TANK])/1000.0:1.0;
}
stock Float:ModBatteryRate(v) {return ModEquipped(v,PART_BATTERY) ? 0.62:1.0;}
stock Float:ModHeat(v) {
    if(ModEquipped(v,PART_RAD)) return 0.72;
    if(ModEquipped(v,PART_HIGHFLOW)) return 0.55;
    return 1.0;
}
stock ModCrash(v) {
    for(new s;s<MOD_SLOTS;s++) ModDamage(v,s,150,4);
}
stock ModApplyLights(v,bool:active) {
    new e,l,a,d,b,t,o;
    GetVehicleParamsEx(v,e,l,a,d,b,t,o);
    SetVehicleParamsEx(v,e,_:active,a,d,b,t,o);
}
stock bool:ModToggleLights(p,v) {
    if(!CanDriveCar(p,v) || !ModEquipped(v,PART_LIGHT)) return false;
    new e,l,a,d,b,t,o;
    GetVehicleParamsEx(v,e,l,a,d,b,t,o);
    ModApplyLights(v,l!=1);
    return true;
}
stock Float:ModArmorFactor(v) {new m[E_MOD_METRIC];ModCurrent(v,m);return float(m[M_ARMOUR])/100.0;}
stock Float:ModTyreFactor(v) {new m[E_MOD_METRIC];ModCurrent(v,m);return float(m[M_TYRE])/100.0;}
stock ModResetDraft(p,v) {
    for(new s;s<MOD_SLOTS;s++) WModDraft[p][s]=VModID[v][s];
}
stock Float:ModSpringFactor(v) {new m[E_MOD_METRIC];ModCurrent(v,m);return float(m[M_SPRING])/100.0;}
stock Float:ModCargoWear(v) {return ModEquipped(v,PART_TIE) ? 0.68:1.0;}
stock ModAppendFinding(p,text[],size) {
    if(WModFound[p]) {
        new added[140];format(added,sizeof added," На склад: %s.",PartCatalogue[WModFound[p]-1][PartName]);
        strcat(text,added,size);WModFound[p]=0;
    }
}
stock Float:ModPayloadFuel(v,capacity) {
    new load=VPayloadWeight[v]+WorldCargoSpace(v);
    if(capacity<1) capacity=1;
    return 1.0+0.12*float(load)/float(capacity)+(VTowTarget[v]?0.20:0.0);
}
