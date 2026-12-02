#define CAMP_COUNT 3
#define CAMP_DIALOG 6100
#define CAMP_SHOP_DIALOG 6101
#define CAMPS_DIALOG 6102
#define HELP_DIALOG 6103
#define HELP_PAGE_DIALOG 6104
new const CampNames[CAMP_COUNT][]={
    "Убежище Гроув","Энджел-Пайн","Форпост Вегаса"
}
;
new const Float:CampPos[CAMP_COUNT][4]={
    {
        2480.0,-1668.0,13.4,180.0
    }
    ,{
        -2105.0,-2480.0,30.6,180.0
    }
    ,{
        2025.0,1007.0,10.8,180.0
    }
}
;
new const Float:CampHalfSize[CAMP_COUNT][2]={{64.0,50.0},{60.0,49.0},{72.0,55.0}};
new CampObjects[CAMP_COUNT][40],CampObjectCount[CAMP_COUNT],CampActors[CAMP_COUNT][4];
new CampSelection[MAX_PLAYERS],ScreamNoticeAfter[MAX_PLAYERS];
stock CampAt(Float:x,Float:y,Float:z) {
    for(new c;c<CAMP_COUNT;c++) if(floatabs(z-CampPos[c][2])<15.0 && floatabs(x-CampPos[c][0])<CampHalfSize[c][0] && floatabs(y-CampPos[c][1])<CampHalfSize[c][1]) return c;
    return -1;
}
stock CampPerimeter(Float:x,Float:y,Float:radius=75.0) {
    for(new c;c<CAMP_COUNT;c++) if((floatabs(x-CampPos[c][0])<CampHalfSize[c][0] && floatabs(y-CampPos[c][1])<CampHalfSize[c][1]) || (x-CampPos[c][0])*(x-CampPos[c][0])+(y-CampPos[c][1])*(y-CampPos[c][1])<radius*radius) return c;
    return -1;
}
stock PlayerCamp(playerid) {
    if(!Auth[playerid] || !Spawned[playerid] || GetPlayerInterior(playerid)!=0 || GetPlayerVirtualWorld(playerid)!=0) return -1;
    new Float:x,Float:y,Float:z;
    if(!GetPlayerPos(playerid,x,y,z)) return -1;
    return CampAt(x,y,z);
}
stock bool:IsCampProtected(playerid) {
    new camp=PlayerCamp(playerid);
    if(camp>=0)return !LivingReady || LWDefense[camp]>0;
    if(!Auth[playerid]||!Spawned[playerid]||GetPlayerVirtualWorld(playerid)!=0||GetPlayerInterior(playerid)!=0)return false;
    new Float:x,Float:y,Float:z;GetPlayerPos(playerid,x,y,z);return WorldRefugeAt(x,y,z)>=0;
}
stock AddCampObject(c,model,Float:dx,Float:dy,Float:dz,Float:angle=0.0) {
    if(CampObjectCount[c]>=40) return INVALID_OBJECT_ID;
    new object=CreateObject(model,CampPos[c][0]+dx,CampPos[c][1]+dy,CampPos[c][2]-1.0+dz,0.0,0.0,angle,180.0);
    CampObjects[c][CampObjectCount[c]++]=object;
    return object;
}
stock LoadCamps() {
    for(new c;c<CAMP_COUNT;c++) {
        CampObjectCount[c]=0;
        // Compact roadside camps: keep the centre, spawn pads and entrances clear.
        AddCampObject(c,3243,-9.0,4.0,0.0,90.0);
        AddCampObject(c,3243,9.0,4.0,0.0,270.0);
        AddCampObject(c,2068,0.0,9.0,2.8);
        // camouflage canopy
        AddCampObject(c,1271,-7.5,-8.0,0.3);
        AddCampObject(c,1271,-8.5,-8.0,0.3);
        AddCampObject(c,1271,-8.0,-8.0,1.1);
        AddCampObject(c,964,7.5,-7.5,0.0);
        AddCampObject(c,937,6.0,-10.0,0.0);
        AddCampObject(c,1442,-4.0,10.0,0.0);
        AddCampObject(c,1442,-3.0,10.0,0.0);
        AddCampObject(c,1217,6.5,-9.5,0.5);
        AddCampObject(c,1432,-5.0,0.0,0.0);
        AddCampObject(c,1432,5.0,0.0,0.0);
        AddCampObject(c,1370,0.0,12.0,0.0);
        for(new side;side<2;side++) for(new segment;segment<4;segment++) AddCampObject(c,1459,side ? 13.0:-13.0,-9.0+float(segment)*6.0,0.5,90.0);
        AddCampObject(c,1459,-8.0,-13.0,0.5);
        AddCampObject(c,1459,8.0,-13.0,0.5);
        AddCampObject(c,1459,-8.0,14.0,0.5);
        AddCampObject(c,1459,8.0,14.0,0.5);
        AddCampObject(c,1238,19.0,-12.0,0.5);
        AddCampObject(c,1238,19.0,-3.0,0.5);
        AddCampObject(c,1238,24.0,-12.0,0.5);
        AddCampObject(c,c==0?2146:c==1?937:1370,-19.0,5.0,0.0);
        new skins[4]={
            73,274,50,287
        }
        ;
        if(c==0) skins[3]=47;
        else if(c==1) skins[3]=162;
        new const Float:staff[4][3]={
            {
                -7.0,-6.0,140.0
            }
            ,{
                7.0,-6.0,220.0
            }
            ,{
                8.0,8.0,180.0
            }
            ,{
                0.0,14.0,180.0
            }
        }
        ;
        new const labels[4][]={
            "Торговец · припасы и оружие","Медик · лечение","Мастерская · тюнинг","Охрана лагеря"
        }
        ;
        for(new a;a<4;a++) {
            CampActors[c][a]=CreateActor(skins[a],CampPos[c][0]+staff[a][0],CampPos[c][1]+staff[a][1],CampPos[c][2],staff[a][2]);
            SetActorInvulnerable(CampActors[c][a],true);
            RussianLabel(labels[a],0xB5E6ACFF,CampPos[c][0]+staff[a][0],CampPos[c][1]+staff[a][1],CampPos[c][2]+1.0,18.0,0);
        }
        new label[320];
        format(label,sizeof label,"%s\nБезопасный лагерь· магазин, медик, склад",CampNames[c]);
        RussianLabel(label,0xB5E6ACFF,CampPos[c][0],CampPos[c][1]-10.0,CampPos[c][2]+1.6,35.0,0);
        RussianLabel(c==0?"Медицинский запас":c==1?"Ремонтный участок":"Топливо и связь",
            0xB5E6ACFF,CampPos[c][0]-19.0,CampPos[c][1]+5.0,CampPos[c][2]+1.6,24.0,0);
        RussianLabel("Стоянка · проезд вдоль конусов",0xB5E6ACFF,CampPos[c][0]+23.0,CampPos[c][1]-12.0,CampPos[c][2]+1.6,24.0,0);
    }
    SetServerRule("coop_camps","%d",CAMP_COUNT);
    return 1;
}
stock CampSpawnPoint(c,slot,&Float:x,&Float:y,&Float:z,&Float:angle) {
    if(c<0 || c>=CAMP_COUNT || slot<0 || slot>=4) return 0;
    new const Float:offsets[4][2]={
        {
            0.0,-3.0
        }
        ,{
            2.0,-3.0
        }
        ,{
            -2.0,-3.0
        }
        ,{
            0.0,-5.0
        }
    }
    ;
    x=CampPos[c][0]+offsets[slot][0];
    y=CampPos[c][1]+offsets[slot][1];
    z=CampPos[c][2];
    angle=CampPos[c][3];
    return 1;
}
stock AssignRandomCamp(playerid) {
    SpawnShieldUntil[playerid]=gettime()+8;
    if(WorldRefugeSpawn(playerid))return CAMP_COUNT;
    new c=random(CAMP_COUNT);
    new ready[CAMP_COUNT],count;
    for(new i;i<CAMP_COUNT;i++) if(CampSpawnReady(i)) ready[count++]=i;
    if(count) c=ready[random(count)];
    CampSpawnPoint(c,random(4),PX[playerid],PY[playerid],PZ[playerid],PA[playerid]);
    Inside[playerid]=0;
    World[playerid]=0;
    return c;
}
stock bool:FreshCampCharacter(playerid) {
    return Revision[playerid]==0 && !DownUntil[playerid] && Inside[playerid]==0 && World[playerid]==0 && Cash[playerid]==500 && HP[playerid]==100.0 && floatabs(PX[playerid]-2495.0)<0.1 && floatabs(PY[playerid]+1687.0)<0.1 && floatabs(PZ[playerid]-13.5)<0.2;
}
stock bool:PrepareFirstCampSpawn(playerid) {
    if(!FreshCampCharacter(playerid)) return true;
    AssignRandomCamp(playerid);
    return SavePlayer(playerid);
    // position + revision commit together, once
}
stock MarkCamps(playerid) {
    for(new c;c<CAMP_COUNT;c++) SetPlayerMapIcon(playerid,40+c,CampPos[c][0],CampPos[c][1],CampPos[c][2],52,0xB5E6ACFF,MAPICON_GLOBAL);
}
stock ShowCamps(playerid) {
    return RussianDialog(playerid,CAMPS_DIALOG,DIALOG_STYLE_LIST,"Лагеря выживших","Убежище Гроув · Лос-Сантос\nЭнджел-Пайн · сельская местность\nФорпост Вегаса · Лас-Вентурас","Отметить","Закрыть");
}
stock ShowCamp(playerid) {
    new c=PlayerCamp(playerid);
    if(c<0 || !NearBase(playerid) || DownUntil[playerid]) return RussianChat(playerid,BAD,"Подойди к центру лагеря. Маршрут можно выбрать на карте.");
    CampSelection[playerid]=c;
    return RussianDialog(playerid,CAMP_DIALOG,DIALOG_STYLE_LIST,CampNames[c],"Купить припасы\nМедик · $50\nСклад и строительство\nМастерская и генератор\nНайти другой лагерь","Выбрать","Закрыть");
}
stock bool:CampTreatment(playerid) {
    if(PlayerCamp(playerid)<0 || !NearBase(playerid) || DownUntil[playerid] || (HP[playerid]>=100.0 && !Bleeding[playerid] && !Fracture[playerid]) || Cash[playerid]<50 || !BeginPlayer(playerid)) return false;
    new camp=PlayerCamp(playerid);
    if(BasePowered[camp] && !BlackoutCircuit(camp,2)) return Rollback();
    new q[250];
    format(q,sizeof q,"UPDATE characters SET cash=cash-50,health=100 WHERE account_id=%d AND cash>=50;",Account[playerid]);
    if(!SQL(q) || Scalar("SELECT changes();")!=1) return Rollback();
    format(q,sizeof q,"UPDATE character_wounds SET bleeding=0,fracture=0 WHERE account_id=%d;",Account[playerid]);
    if(!SQL(q) || !CommitPlayer(playerid,"camp_medic")) return Rollback();
    Cash[playerid]-=50;
    HP[playerid]=100.0;
    Bleeding[playerid]=false;
    Fracture[playerid]=false;
    SetPlayerHealth(playerid,100.0);
    GivePlayerMoney(playerid,-50);
    return true;
}
stock CampDialogResponse(playerid,dialogid,response,listitem) {
    if(dialogid!=CAMP_DIALOG && dialogid!=CAMP_SHOP_DIALOG && dialogid!=CAMPS_DIALOG) return 0;
    if(!response || !Auth[playerid] || !Spawned[playerid]) return 1;
    if(dialogid==CAMPS_DIALOG) {
        if(listitem>=0 && listitem<CAMP_COUNT) {
            MarkCampEntrance(playerid,listitem);
            RussianChat(playerid,COLOR,"Лагерь отмечен на радаре. Услуги доступны в убежище.");
        }
        return 1;
    }
    if(PlayerCamp(playerid)!=CampSelection[playerid] || !NearBase(playerid) || DownUntil[playerid]) return RussianChat(playerid,BAD,"Ты вышел из зоны обслуживания лагеря.");
    if(dialogid==CAMP_SHOP_DIALOG) {
        new items[]={
            0,1,2,10,11,3,4,8
        }
        ;
        if(listitem>=0 && listitem<sizeof items) Message(playerid,Buy(playerid,items[listitem]));
        return 1;
    }
    switch(listitem) {
        case 0:RussianDialog(playerid,CAMP_SHOP_DIALOG,DIALOG_STYLE_LIST,"Припасы лагеря","Еда — $25\nВода — $10\nАптечка — $50\nБинт — $20\nШина — $30\nВакцина — $120\nТопливо — $40\nИнструменты — $150","Купить","Закрыть");
        case 1:Message(playerid,CampTreatment(playerid));
        case 2:RussianDialog(playerid,HELP_PAGE_DIALOG,DIALOG_STYLE_MSGBOX,"Склад","Открой рюкзак в планшете, выбери предмет и перенеси его на склад. Склад и постройки сохраняются.","Закрыть","");
        case 3:RussianDialog(playerid,HELP_PAGE_DIALOG,DIALOG_STYLE_MSGBOX,"Мастерская","Поставь генератор, заправь его и включи. Построй верстак, затем подгони свою машину для тюнинга.","Закрыть","");
        case 4:ShowCamps(playerid);
    }
    return 1;
}
