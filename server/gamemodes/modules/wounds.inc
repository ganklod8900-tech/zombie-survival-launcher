stock ApplyInjury(playerid,Float:loss) {
    if(loss<=0.0 || HP[playerid]<=0.0) return 0;
    new reduction=10-SkillLevel(playerid,2);
    if(!Bleeding[playerid] && random(1000)<35*reduction) { Bleeding[playerid]=true; SendClientMessage(playerid,BAD,"Bleeding: /use bandage. /wounds shows injuries."); }
    if(loss>=20.0 && !Fracture[playerid] && random(1000)<25*reduction) { Fracture[playerid]=true; SendClientMessage(playerid,BAD,"Fracture: movement limited. /use splint."); }
    return 1;
}
stock ShowWounds(playerid) {
    new msg[120];format(msg,sizeof msg,"Bleeding: %d | fracture: %d | bandage heals bleeding; splint heals fracture",_:Bleeding[playerid],_:Fracture[playerid]);SendClientMessage(playerid,COLOR,msg);
}
