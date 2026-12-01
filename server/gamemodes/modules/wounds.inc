stock ApplyInjury(playerid,Float:loss) {
    if(loss<=0.0 || HP[playerid]<=0.0) return 0;
    new reduction=10-SkillLevel(playerid,2);
    if(!Bleeding[playerid] && random(1000)<35*reduction) { Bleeding[playerid]=true; RussianChat(playerid,BAD,"Кровотечение. Используй бинт из рюкзака."); }
    if(loss>=20.0 && !Fracture[playerid] && random(1000)<25*reduction) { Fracture[playerid]=true; RussianChat(playerid,BAD,"Перелом ограничивает движение. Наложи шину."); }
    return 1;
}
stock ShowWounds(playerid) {
    new msg[320];format(msg,sizeof msg,"Кровотечение: %d · перелом: %d. Используй бинт или шину.",_:Bleeding[playerid],_:Fracture[playerid]);RussianChat(playerid,COLOR,msg);
}
