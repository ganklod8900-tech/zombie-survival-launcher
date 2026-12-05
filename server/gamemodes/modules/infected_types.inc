new ZScreamAfter[ZCOUNT],ZScreamWindup[ZCOUNT],ZAlertAfter[MAX_PLAYERS];
stock InfectedKind(slot) {switch(slot%10) {case 7:return 1;case 8:return 2;case 9:return 3;}return 0;}
stock InfectedSkin(kind,region,variant) {
    if(kind==3) return 264;
    if(kind==2) return 230;
    if(kind==1) return 68;
    if(variant%3!=0) return 137;
    switch(region) {
        case REGION_LS:return 70;
        case REGION_SF:return 153;
        case REGION_RURAL:return 158;
    }
    return 137;
}
stock Float:InfectedHP(kind) {new Float:base=kind==3 ? 360.0:kind==2 ? 110.0:kind==1 ? 140.0:160.0;return base*(Difficulty==0 ? 0.7:Difficulty==2 ? 1.25:1.0);}
stock NPC_MOVE_TYPE:InfectedMove(kind) {return kind==2 ? NPC_MOVE_TYPE_SPRINT:kind==3 ? NPC_MOVE_TYPE_WALK:Difficulty==2 ? NPC_MOVE_TYPE_JOG:NPC_MOVE_TYPE_WALK;}
stock Float:InfectedHit(kind) {return (kind==3 ? 16.0:kind==2 ? 6.0:kind==1 ? 7.0:8.0)*(Difficulty==0 ? 0.625:Difficulty==2 ? 1.5:1.0);}
stock ScreamInfected(slot,target,Float:x,Float:y,Float:z) {
    if(ZKind[slot]!=1 || ZScreamAfter[slot]>gettime()) return 0;
    if(target==INVALID_PLAYER_ID || IsCampProtected(target)) {
        ZScreamWindup[slot]=0;
        return 0;
    }
    if(!ZScreamWindup[slot]) {
        ZScreamWindup[slot]=gettime()+2;
        if(ScreamNoticeAfter[target]<=gettime()) {
            ScreamNoticeAfter[target]=gettime()+35;
            HudNotice(target,"Крикун готовится позвать орду. Оторвись или останови его.");
        }
        return 0;
    }
    if(ZScreamWindup[slot]>gettime()) return 0;
    ZScreamWindup[slot]=0;
    ZScreamAfter[slot]=gettime()+45;
    EmitNoise(12000+slot,x,y,z,137.0,10);
    return 1;
}

new ZMemoryUntil[ZCOUNT],ZWanderAt[ZCOUNT];
new ZStunnedUntil[ZCOUNT],ZSwingReadyAt[ZCOUNT],ZSwingSerial[ZCOUNT];
new bool:ZStunned[ZCOUNT],bool:ZSwingCooldown[ZCOUNT];
new Float:ZTrail[ZCOUNT][3];

stock ResetInfectedSenses(slot) {
    ZScreamWindup[slot]=0;
    ZScreamAfter[slot]=0;
    ZMemoryUntil[slot]=0;
    ZWanderAt[slot]=0;
    ZTarget[slot]=INVALID_PLAYER_ID;
    ZStunned[slot]=false;
    ZSwingCooldown[slot]=false;
    ZSwingSerial[slot]++;
}
stock InfectedSlot(npcid) {
    if(!NPC_IsValid(npcid)) return -1;
    for(new slot;slot<ZCOUNT;slot++) if(Zombie[slot]==npcid) return slot;
    return -1;
}
stock bool:InfectedCanAct(slot) {
    if(!ZStunned[slot]) return true;
    if(ZStunnedUntil[slot]-GetTickCount()>0) return false;
    ZStunned[slot]=false;
    NPC_ClearAnimations(Zombie[slot]);
    return true;
}
stock StaggerInfected(slot,WEAPON:weaponid) {
    new n=Zombie[slot],duration=weaponid>=WEAPON_FIST && weaponid<=WEAPON_CANE ? 1050:700;
    ZStunned[slot]=true;
    ZStunnedUntil[slot]=GetTickCount()+duration;
    ZSwingSerial[slot]++;
    ZSwingCooldown[slot]=false;
    ZScreamWindup[slot]=0;
    NPC_StopMeleeAttack(n);
    NPC_StopMove(n);
    NPC_ClearAnimations(n);
    NPC_ApplyAnimation(n,"PED","HIT_front",4.1,false,false,false,false,duration);
    return 1;
}
forward LandInfectedSwing(slot,npcid,serial,target,generation);
public LandInfectedSwing(slot,npcid,serial,target,generation) {
    if(Zombie[slot]!=npcid || ZSwingSerial[slot]!=serial || !NPC_IsValid(npcid) || NPC_IsDead(npcid) ||
        !InfectedCanAct(slot) || !NPC_IsMeleeAttacking(npcid) || Generation[target]!=generation || !Auth[target] || !Spawned[target] || DownUntil[target] ||
        NPC_GetVirtualWorld(npcid)!=GetPlayerVirtualWorld(target) || NPC_GetInterior(npcid)!=GetPlayerInterior(target)) return 1;
    new Float:x,Float:y,Float:z;
    if(!NPC_GetPos(npcid,x,y,z) || !IsPlayerInRangeOfPoint(target,1.9,x,y,z)) return 1;
    if(Hurt(target,InfectedHit(ZKind[slot]),true) && ZDomain[slot]!=2 && Infection[target]<=0.0 && random(100)<30) Infection[target]=1.0;
    return 1;
}
stock StartInfectedSwing(slot,target) {
    if(!InfectedCanAct(slot)) return 0;
    new n=Zombie[slot],now=GetTickCount();
    NPC_StopMove(n);
    if(ZSwingCooldown[slot] && ZSwingReadyAt[slot]-now>0) return 0;
    ZSwingCooldown[slot]=true;
    ZSwingReadyAt[slot]=now+1900;
    NPC_MeleeAttack(n,700);
    SetTimerEx("LandInfectedSwing",440,false,"iiiii",slot,n,++ZSwingSerial[slot],target,Generation[target]);
    return 1;
}
public OnNPCTakeDamage(npcid,issuerid,Float:amount,WEAPON:weaponid,bodypart) {
    #pragma unused bodypart
    new slot=InfectedSlot(npcid);
    if(slot>=0 && !NPC_IsDead(npcid) && issuerid>=0 && issuerid<MAX_PLAYERS && Auth[issuerid] && Spawned[issuerid] && amount>0.0) StaggerInfected(slot,weaponid);
    return 1;
}
public OnNPCGiveDamage(npcid,damagedid,Float:amount,WEAPON:weaponid,bodypart) {
    #pragma unused amount,weaponid,bodypart
    // The animation can trigger a native melee report. Only the timed swing
    // above owns infected damage, so a late report cannot hit after a stagger.
    if(InfectedSlot(npcid)<0) return 1;
    if(damagedid>=0 && damagedid<MAX_PLAYERS && Auth[damagedid] && Spawned[damagedid]) {
        SetPlayerHealth(damagedid,HP[damagedid]);SetPlayerArmour(damagedid,Armour[damagedid]);
    }
    return 0;
}
stock Float:InfectedSightRange(kind,bool:crouched,bool:night,difficulty) {
    new Float:range=kind==2 ? 40.0:kind==1 ? 36.0:kind==3 ? 25.0:32.0;
    if(difficulty==0) range*=0.8;
    else if(difficulty==2) range*=1.14;
    if(night) range*=0.72;
    if(crouched) range*=0.39;
    return range;
}
stock bool:InfectedCone(Float:angle,Float:dx,Float:dy,Float:range) {
    new Float:distance=dx*dx+dy*dy;
    if(distance>range*range) return false;
    if(distance<=16.0) return true;
    return (-floatsin(angle,degrees)*dx+floatcos(angle,degrees)*dy)>=0.43*floatsqroot(distance);
}
stock bool:InfectedGroundView(Float:x,Float:y,Float:z,Float:tx,Float:ty,Float:tz) {
    if(floatabs(z-tz)>5.0) return false;
    new Float:dx=tx-x,Float:dy=ty-y,Float:dz=tz-z;
    for(new sample=1;sample<6;sample++) {
        new Float:t=float(sample)/6.0,Float:ground;
        if(!TerrainHeight(x+dx*t,y+dy*t,ground) || ground>z+dz*t+0.75) return false;
    }
    return true;
}
stock bool:InfectedBarrierView(Float:x,Float:y,Float:z,Float:tx,Float:ty,Float:tz) {
    if(CampBlocksCrossing(x,y,tx,ty,tz)) return false;
    new Float:dx=tx-x,Float:dy=ty-y,Float:length=dx*dx+dy*dy;
    if(length<0.01) return true;
    for(new i;i<STRUCTURES;i++) if(StructureDB[i] && StructureHP[i]>0.0) {
        new Float:t=((StructurePos[i][0]-x)*dx+(StructurePos[i][1]-y)*dy)/length;
        if(t<=0.0 || t>=1.0 || floatabs(StructurePos[i][2]-(z+(tz-z)*t))>2.4) continue;
        new Float:a=x+dx*t-StructurePos[i][0],Float:b=y+dy*t-StructurePos[i][1];
        if(a*a+b*b<2.5) return false;
    }
    return true;
}
stock InfectedVisualTarget(slot,Float:x,Float:y,Float:z) {
    new Float:angle;
    if(!NPC_GetFacingAngle(Zombie[slot],angle)) return INVALID_PLAYER_ID;
    new hour=GetWorldTime();
    new bool:night=hour>=21 || hour<6 || NightDockArea(x,y);
    new best=INVALID_PLAYER_ID,Float:nearest=2500.0;
    for(new p;p<MAX_PLAYERS;p++) {
        if(!Auth[p] || !Spawned[p] || DownUntil[p] || GetPlayerVirtualWorld(p)!=0 ||
           GetPlayerInterior(p)!=0 || SpawnShieldUntil[p]>gettime() || IsCampProtected(p) ||
           NearBase(p)>0 || SafeDistrict(p)>=0) continue;
        new Float:tx,Float:ty,Float:tz;GetPlayerPos(p,tx,ty,tz);
        new Float:dx=tx-x,Float:dy=ty-y,Float:distance=dx*dx+dy*dy;
        if(distance>=nearest || !InfectedCone(angle,dx,dy,BlackoutVision(p,InfectedSightRange(ZKind[slot],GetPlayerSpecialAction(p)==SPECIAL_ACTION_DUCK,night,Difficulty),night))) continue;
        if(!InfectedBarrierView(x,y,z,tx,ty,tz) || !InfectedGroundView(x,y,z,tx,ty,tz)) continue;
        best=p;nearest=distance;
    }
    return best;
}
stock bool:InfectedStep(slot,Float:x,Float:y,Float:z,Float:tx,Float:ty,NPC_MOVE_TYPE:move) {
    new Float:dx=tx-x,Float:dy=ty-y,Float:distance=floatsqroot(dx*dx+dy*dy);
    if(distance<0.65) {NPC_StopMove(Zombie[slot]);return false;}
    new Float:scale=(distance>7.0 ? 7.0:distance)/distance;
    dx*=scale;dy*=scale;
    for(new attempt;attempt<3;attempt++) {
        new Float:mx=x+dx,Float:my=y+dy,Float:ground;
        if(attempt==1) {mx=x+dx*0.65-dy*0.50;my=y+dy*0.65+dx*0.50;}
        if(attempt==2) {mx=x+dx*0.65+dy*0.50;my=y+dy*0.65-dx*0.50;}
        if(!TerrainWalkable(mx,my,ground) || floatabs(ground+0.9-z)>2.65 || LivingProtectedAt(mx,my,ground+0.9)) continue;
        if(!InfectedBarrierView(x,y,z,mx,my,ground+0.9) || !InfectedGroundView(x,y,z,mx,my,ground+0.9)) continue;
        NPC_Move(Zombie[slot],mx,my,ground+0.9,move,NPC_MOVE_SPEED_AUTO,0.45);
        return true;
    }
    NPC_StopMove(Zombie[slot]);
    return false;
}
stock InfectedFootsteps(p) {
    if(GetPlayerVirtualWorld(p)!=0 || GetPlayerInterior(p)!=0 || GetPlayerState(p)!=PLAYER_STATE_ONFOOT ||
        GetPlayerSpecialAction(p)==SPECIAL_ACTION_DUCK || IsCampProtected(p)) return 0;
    new KEY:keys,up,side;
    GetPlayerKeys(p,keys,up,side);
    if(!(keys & KEY_SPRINT) || (!up && !side)) return 0;
    EmitNoise(14000+p,PX[p],PY[p],PZ[p],16.0,2);
    return 1;
}
