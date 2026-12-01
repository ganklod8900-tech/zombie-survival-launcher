// XP changes are staged inside the same transaction as the rewarded action.
stock SkillLevel(playerid,skill) { if(skill<0 || skill>2) return 0; new level=XP[playerid][skill]/100; return level>5 ? 5:level; }
stock NextXP(playerid,skill,amount) { new value=XP[playerid][skill]+amount; return value>500 ? 500:value; }
stock bool:StageXP(playerid,skill,amount) {
    new columns[3][]={"survival","mechanics","medicine"};
    if(skill<0 || skill>2 || amount<0) return false;
    new q[200]; format(q,sizeof q,"UPDATE characters SET %s=%d WHERE account_id=%d;",columns[skill],NextXP(playerid,skill,amount),Account[playerid]); return SQL(q);
}
stock AcceptXP(playerid,skill,amount) { XP[playerid][skill]=NextXP(playerid,skill,amount); }
stock ShowSkills(playerid) {
    new msg[160];
    format(msg,sizeof msg,"Survival %d (%d/500 XP): needs -%d%%",SkillLevel(playerid,0),XP[playerid][0],6*SkillLevel(playerid,0)); SendClientMessage(playerid,COLOR,msg);
    format(msg,sizeof msg,"Mechanics %d (%d/500 XP): repair time -%d%%",SkillLevel(playerid,1),XP[playerid][1],8*SkillLevel(playerid,1)); SendClientMessage(playerid,COLOR,msg);
    format(msg,sizeof msg,"Medicine %d (%d/500 XP): medkit +%d HP, fewer wounds",SkillLevel(playerid,2),XP[playerid][2],5*SkillLevel(playerid,2)); SendClientMessage(playerid,COLOR,msg);
}

stock Float:NeedsRate(playerid) { return (1.0-0.06*SkillLevel(playerid,0)-0.03*LivingRank(playerid,2))*(Role[playerid]==3 ? 0.9:1.0)*(Difficulty==0 ? 0.75:Difficulty==2 ? 1.25:1.0); }
