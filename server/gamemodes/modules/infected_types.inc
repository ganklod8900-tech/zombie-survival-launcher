new ZKind[ZCOUNT],ZScreamAfter[ZCOUNT];
stock InfectedKind(slot) {switch(slot%10) {case 7:return 1;case 8:return 2;case 9:return 3;}return 0;}
stock Float:InfectedHP(kind) {new Float:base=kind==3 ? 360.0:kind==2 ? 110.0:kind==1 ? 140.0:160.0;return base*(Difficulty==0 ? 0.7:Difficulty==2 ? 1.25:1.0);}
stock NPC_MOVE_TYPE:InfectedMove(kind) {return kind==2 ? NPC_MOVE_TYPE_SPRINT:kind==3 ? NPC_MOVE_TYPE_WALK:Difficulty==2 ? NPC_MOVE_TYPE_JOG:NPC_MOVE_TYPE_WALK;}
stock Float:InfectedHit(kind) {return (kind==3 ? 16.0:kind==2 ? 6.0:kind==1 ? 7.0:8.0)*(Difficulty==0 ? 0.625:Difficulty==2 ? 1.5:1.0);}
stock ScreamInfected(slot,target,Float:x,Float:y,Float:z) {
    if(ZKind[slot]!=1 || target==INVALID_PLAYER_ID || IsCampProtected(target) || ZScreamAfter[slot]>gettime()) return 0;
    ZScreamAfter[slot]=gettime()+45;EmitNoise(12000+slot,x,y,z,230.0,12);
    if(ScreamNoticeAfter[target]<=gettime()) {ScreamNoticeAfter[target]=gettime()+45;HudNotice(target,"SCREAMER NEARBY - BREAK CONTACT",6);}
    return 1;
}
