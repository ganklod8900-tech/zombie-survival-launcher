#define INFECTED_BODIES 32
new BodyExpire[INFECTED_BODIES],BodySerial[INFECTED_BODIES],BodyItem[INFECTED_BODIES],BodySequence;
new BodyPickup[INFECTED_BODIES],Text3D:BodyLabel[INFECTED_BODIES],Float:BodyPos[INFECTED_BODIES][3];

stock InfectedBodyClear(slot) {
    if(!BodyExpire[slot]) return 0;
    if(IsValidPickup(BodyPickup[slot])) DestroyPickup(BodyPickup[slot]);
    if(IsValid3DTextLabel(BodyLabel[slot])) Delete3DTextLabel(BodyLabel[slot]);
    BodyExpire[slot]=0;
    return 1;
}
stock InfectedBodyTick() {
    for(new i;i<INFECTED_BODIES;i++) if(BodyExpire[i] && BodyExpire[i]<=gettime()) InfectedBodyClear(i);
}
stock InfectedBodyDrop(kind,Float:x,Float:y,Float:z) {
    new slot=0;
    for(new i;i<INFECTED_BODIES;i++) {
        if(!BodyExpire[i]) {slot=i;break;}
        if(BodyExpire[i]<BodyExpire[slot]) slot=i;
    }
    InfectedBodyClear(slot);
    new const drops[]={10,9,6,0,1,6,9,10};
    BodyItem[slot]=kind==3 ? 7:kind==1 ? 10:drops[random(sizeof drops)];
    BodyExpire[slot]=gettime()+150;
    BodySerial[slot]=++BodySequence;
    BodyPos[slot][0]=x;BodyPos[slot][1]=y;BodyPos[slot][2]=z;
    BodyPickup[slot]=CreatePickup(1264,1,x,y,z-0.35,0);
    BodyLabel[slot]=RussianLabel("Добыча заражённого · Alt",0xDEA773FF,x,y,z+0.3,12.0,0);
    return 1;
}
stock bool:InfectedBodyTake(p,slot,serial) {
    if(slot<0 || slot>=INFECTED_BODIES || serial!=BodySerial[slot] || BodyExpire[slot]<=gettime() ||
       DownUntil[p] || GetPlayerVirtualWorld(p)!=0 || GetPlayerInterior(p)!=0 ||
       !IsPlayerInRangeOfPoint(p,3.1,BodyPos[slot][0],BodyPos[slot][1],BodyPos[slot][2]) || !BeginPlayer(p)) return false;
    if(!Grant(p,BodyItem[slot],1) || !CommitPlayer(p,"infected_loot")) return Rollback();
    new text[100];format(text,sizeof text,"Найдено: %s.",ItemLabels[BodyItem[slot]]);
    InfectedBodyClear(slot);
    HudNotice(p,text);
    return true;
}
