#define CAMP_ARMORY_PAGE 77
#define ARMORY_AMMO_LIMIT 240

enum E_ARMORY_OFFER { ARM_WEAPON, ARM_PRICE, ARM_AMMO, ARM_REFILL };
new const ArmoryOffers[][E_ARMORY_OFFER]={
    {22,90,24,24}, {25,175,12,32}, {28,245,45,45}, {30,335,60,60}
};
new const ArmoryNames[][]={"Пистолет","Помповый дробовик","Узи","Карабин"};

stock bool:CampArmoryNear(p) {
    if(!Healthy || !Auth[p] || !Spawned[p] || DownUntil[p] || IsPlayerInAnyVehicle(p)) return false;
    new camp=PlayerCamp(p);
    if(camp<0) return false;
    new actor=CampActors[camp][0],Float:x,Float:y,Float:z;
    return IsValidActor(actor) && GetActorPos(actor,x,y,z) && IsPlayerInRangeOfPoint(p,4.5,x,y,z);
}
stock ArmoryOwned(p,slot,&ammo) {
    new q[160];
    format(q,sizeof q,"SELECT weapon,ammo FROM weapons WHERE account_id=%d AND slot=%d;",Account[p],slot);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    ammo=0;
    if(!r) {FailClosed("Armory inventory");return -1;}
    new weapon;
    if(DB_GetRowCount(r)) {weapon=DB_GetFieldInt(r,0);ammo=DB_GetFieldInt(r,1);}
    DB_FreeResultSet(r);
    return weapon;
}
stock bool:CampArmoryBuy(p,offer) {
    if(offer<0 || offer>=sizeof ArmoryOffers || !CampArmoryNear(p)) return false;
    new weapon=ArmoryOffers[offer][ARM_WEAPON],slot=_:GetWeaponSlot(WEAPON:weapon),ammo;
    new owned=ArmoryOwned(p,slot,ammo);
    if(owned<0) return false;
    if(owned && owned!=weapon) {HudNotice(p,"Эта ячейка уже занята другим оружием.");return false;}
    new grant=ArmoryOffers[offer][ARM_AMMO];
    new price=owned?ArmoryOffers[offer][ARM_REFILL]:ArmoryOffers[offer][ARM_PRICE];
    if(ammo+grant>ARMORY_AMMO_LIMIT) {HudNotice(p,"Боезапас почти полон. Пачка целиком не поместится.");return false;}
    if(Cash[p]<price) {HudNotice(p,"Не хватает денег.");return false;}
    if(!BeginPlayer(p)) return false;
    new q[320];
    format(q,sizeof q,"UPDATE characters SET cash=cash-%d WHERE account_id=%d AND cash>=%d;",price,Account[p],price);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    format(q,sizeof q,"INSERT INTO weapons(account_id,slot,weapon,ammo) VALUES(%d,%d,%d,%d) ON CONFLICT(account_id,slot) DO UPDATE SET ammo=weapons.ammo+%d WHERE weapons.weapon=excluded.weapon AND weapons.ammo+%d<=%d;",Account[p],slot,weapon,grant,grant,grant,ARMORY_AMMO_LIMIT);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    if(!CommitPlayer(p,owned?"armory_ammo":"armory_weapon")) return false;
    Cash[p]-=price;GivePlayerMoney(p,-price);
    WeaponPendingUntil[p][slot]=GetTickCount()+3000;
    if(!owned) GivePlayerWeapon(p,WEAPON:weapon,grant);
    else SetPlayerAmmo(p,WEAPON:weapon,ammo+grant);
    new message[120];
    format(message,sizeof message,"%s · %d патронов · -$%d",ArmoryNames[offer],grant,price);
    HudNotice(p,message);
    return true;
}
