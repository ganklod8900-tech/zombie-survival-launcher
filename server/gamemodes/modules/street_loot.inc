// An outdoor sweep shares the local stock with everyone on this server.
#define STREET_SEARCH_MS 3500
#define STREET_BLOCK_REST 180
#define STREET_PLAYER_REST 25

new bool:StreetSearching[MAX_PLAYERS],StreetSearchAt[MAX_PLAYERS],StreetSearchCell[MAX_PLAYERS];
new Float:StreetOrigin[MAX_PLAYERS][3];

stock StreetCell(p) {
    if(!Healthy || !Auth[p] || !Spawned[p] || DownUntil[p] || WVehicle[p] ||
        GetPlayerVirtualWorld(p)!=0 || GetPlayerInterior(p)!=0 ||
        IsPlayerInAnyVehicle(p) || (GetPlayerState(p)!=PLAYER_STATE_ONFOOT && !IsPlayerNPC(p))) return -1;
    new Float:x,Float:y,Float:z,Float:ground;
    GetPlayerPos(p,x,y,z);
    if(CampBoundaryXY(x,y)>=0 || !TerrainHeight(x,y,ground) || ground<=0.5 || floatabs(z-ground)>3.5) return -1;
    return floatround((x+3000.0)/100.0,floatround_floor)*60+floatround((y+3000.0)/100.0,floatround_floor);
}
stock StreetRest(p,cell) {
    new q[220];format(q,sizeof q,"SELECT max(value+0) FROM world_state WHERE key IN('street_block_%d','street_player_%d');",cell,Account[p]);
    new left=Scalar(q)-gettime();
    return left>0?left:0;
}
stock bool:StreetReserve(const kind[],id,now,period) {
    new q[280];format(q,sizeof q,"INSERT INTO world_state VALUES('street_%s_%d','%d') ON CONFLICT(key) DO UPDATE SET value=excluded.value WHERE world_state.value+0<=%d;",kind,id,now+period,now);
    return SQL(q) && Scalar("SELECT changes();")==1;
}
stock StreetStart(p) {
    new cell=StreetCell(p),left,notice[160];
    if(cell<0) return HudNotice(p,"Для поиска выйди на улицу за стены лагеря и встань на землю.");
    if(StreetSearching[p]) return HudNotice(p,"Обыск уже идёт. Стой на месте.");
    left=StreetRest(p,cell);
    if(left) {
        format(notice,sizeof notice,"Здесь пока пусто. Подожди %d сек. или попробуй в соседнем квартале.",left);
        return HudNotice(p,notice);
    }
    if(BagSize(p)>=20) return HudNotice(p,"Рюкзак полон. Освободи одно место.");
    GetPlayerPos(p,StreetOrigin[p][0],StreetOrigin[p][1],StreetOrigin[p][2]);
    StreetSearchCell[p]=cell;
    StreetSearchAt[p]=GetTickCount();
    StreetSearching[p]=true;
    HudNotice(p,"Обыскиваешь окрестности. Стой на месте около 4 секунд.");
    return 1;
}
stock StreetCancel(p,bool:notify=false) {
    if(!StreetSearching[p]) return 0;
    StreetSearching[p]=false;
    if(notify) HudNotice(p,"Обыск прерван. Остановись и попробуй снова через Alt.");
    return 1;
}
stock StreetTick(p) {
    if(!StreetSearching[p]) return 0;
    new cell=StreetCell(p);
    if(cell!=StreetSearchCell[p] || !IsPlayerInRangeOfPoint(p,2.5,StreetOrigin[p][0],StreetOrigin[p][1],StreetOrigin[p][2]))
        return StreetCancel(p,true);
    if(GetTickCount()-StreetSearchAt[p]<STREET_SEARCH_MS) return 0;
    StreetCancel(p);

    new stage,site;
    if(!FieldIntroRead(p,stage,site) || !BeginPlayer(p)) return HudNotice(p,"Обыск не удался. Попробуй ещё раз.");
    new now=gettime();
    if(!StreetReserve("block",cell,now,STREET_BLOCK_REST) || !StreetReserve("player",Account[p],now,STREET_PLAYER_REST)) {
        Rollback();
        return HudNotice(p,"Здесь уже поискали. Попробуй через паузу или перейди в соседний квартал.");
    }
    new const supplies[]={0,0,1,1,5,6,6,7,9,10};
    new item=stage<2?10:supplies[random(sizeof supplies)];
    if(!Grant(p,item,1) || (stage<2 && !FieldStageStreet(p)) || !CommitPlayer(p,"street_search")) {
        Rollback();
        return HudNotice(p,"Не удалось забрать припасы. Проверь, есть ли место в рюкзаке.");
    }
    new message[170];
    if(stage<2) {
        if(IntroStreetDone(p)) format(message,sizeof message,"Найдено: %s. Иди к отмеченным воротам. У ворот: Alt → Вызвать охрану.",ItemLabels[item]);
        else format(message,sizeof message,"Найдено: %s. Вернись в лагерь за наградой. Подробности в меню M.",ItemLabels[item]);
    } else format(message,sizeof message,"Окрестности обысканы. Найдено: %s.",ItemLabels[item]);
    HudNotice(p,message,10);
    return 1;
}
