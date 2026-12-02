#define LW_EDIT_MAX 128
new LWEditObjects[LW_EDIT_MAX][5],LWEditActor[LW_EDIT_MAX],LWEditID[LW_EDIT_MAX],LWEditKind[LW_EDIT_MAX],LWEditCount;
new Float:LWEditPos[LW_EDIT_MAX][3],LWEditRadius[LW_EDIT_MAX],LWEditZone[LW_EDIT_MAX],Text3D:LWEditLabel[LW_EDIT_MAX];
new LWPreview[MAX_PLAYERS],LWPreviewKind[MAX_PLAYERS],LWPreviewModel[MAX_PLAYERS],LWPreviewID[MAX_PLAYERS],LWPreviewRevision[MAX_PLAYERS];
new const LWPalette[12]={
    1271,1459,3594,3243,2068,1294,964,937,1370,1238,837,1432
}
;
new const LWPaletteNames[12][]={
    "Ящик припасов","Баррикада","Разбитая машина","Палатка выживших","Маскировочный навес","Фонарь","Контейнер","Верстак","Бочка с топливом","Дорожный конус","Упавшее дерево","Стол лагеря"
}
;
stock bool:LivingCanEdit(p) {
    if(!Healthy||!Auth[p]||!Spawned[p]||DownUntil[p]||GetPlayerVirtualWorld(p)!=0||GetPlayerInterior(p)!=0)return false;
    new q[160];
    format(q,sizeof q,"SELECT count(*) FROM lws_editors WHERE account_id=%d;",Account[p]);
    return Scalar(q)==1;
}
stock WorldRefugeAt(Float:x,Float:y,Float:z,Float:radius=45.0) {
    for(new i;i<LWEditCount;i++)if(LWEditKind[i]==2&&floatabs(z-LWEditPos[i][2])<8.0&&(x-LWEditPos[i][0])*(x-LWEditPos[i][0])+(y-LWEditPos[i][1])*(y-LWEditPos[i][1])<radius*radius)return i;
    return -1;
}
stock WorldZoneAt(Float:x,Float:y,Float:z) {
    for(new i;i<LWEditCount;i++)if(LWEditKind[i]==3&&floatabs(z-LWEditPos[i][2])<30.0&&(x-LWEditPos[i][0])*(x-LWEditPos[i][0])+(y-LWEditPos[i][1])*(y-LWEditPos[i][1])<float(LWEditRadius[i]*LWEditRadius[i]))return i;
    return -1;
}
stock WorldRefugeSpawn(p) {
    new choices[8],n;
    for(new i;i<LWEditCount&&n<8;i++)if(LWEditKind[i]==2)choices[n++]=i;
    if(!n||random(3+n)<3)return 0;
    new i=choices[random(n)];
    PX[p]=LWEditPos[i][0];
    PY[p]=LWEditPos[i][1]-3.0;
    PZ[p]=LWEditPos[i][2]+0.9;
    PA[p]=180.0;
    Inside[p]=0;
    World[p]=0;
    return 1;
}
stock EditorClearWorld() {
    for(new i;i<LWEditCount;i++){
        for(new k;k<5;k++)if(IsValidObject(LWEditObjects[i][k]))DestroyObject(LWEditObjects[i][k]);
        if(IsValidActor(LWEditActor[i]))DestroyActor(LWEditActor[i]);
        if(LWEditZone[i]!=INVALID_GANG_ZONE)GangZoneDestroy(LWEditZone[i]);
        if(IsValid3DTextLabel(LWEditLabel[i]))Delete3DTextLabel(LWEditLabel[i]);
    }
    LWEditCount=0;
}
stock bool:EditorLoadWorld() {
    EditorClearWorld();
    new DBResult:r=DB_ExecuteQuery(Database,"SELECT id,kind,model,x,y,z,rx,ry,rz,radius FROM lws_edits WHERE deleted=0 ORDER BY id LIMIT 128;");
    if(!r)return false;
    for(new row,n=DB_GetRowCount(r);row<n;row++){
        new i=LWEditCount++;
        LWEditID[i]=DB_GetFieldInt(r,0);
        LWEditKind[i]=DB_GetFieldInt(r,1);
        LWEditRadius[i]=DB_GetFieldInt(r,9);
        for(new k;k<3;k++)LWEditPos[i][k]=DB_GetFieldFloat(r,k+3);
        for(new k;k<5;k++)LWEditObjects[i][k]=INVALID_OBJECT_ID;
        LWEditActor[i]=INVALID_ACTOR_ID;
        LWEditZone[i]=INVALID_GANG_ZONE;
        LWEditLabel[i]=Text3D:INVALID_3DTEXT_ID;
        new Float:x=LWEditPos[i][0],Float:y=LWEditPos[i][1],Float:z=LWEditPos[i][2];
        if(LWEditKind[i]==0)LWEditObjects[i][0]=CreateObject(DB_GetFieldInt(r,2),x,y,z,DB_GetFieldFloat(r,6),DB_GetFieldFloat(r,7),DB_GetFieldFloat(r,8),180.0);
        else if(LWEditKind[i]==2){
            LWEditObjects[i][0]=CreateObject(3243,x-6,y+3,z,0,0,90);
            LWEditObjects[i][1]=CreateObject(1271,x+5,y,z+0.4,0,0,0);
            LWEditObjects[i][2]=CreateObject(1459,x-6,y-6,z+0.7,0,0,0);
            LWEditObjects[i][3]=CreateObject(1459,x+6,y-6,z+0.7,0,0,0);
            LWEditActor[i]=CreateActor(47,x+4,y+3,z+0.9,180);
            SetActorInvulnerable(LWEditActor[i],true);
            LWEditLabel[i]=RussianLabel("Убежище игрока\nБезопасная зона · M открывает планшет",0xB5E6ACFF,x,y,z+2.0,45.0,0);
        }
        else if(LWEditKind[i]==3){
            LWEditZone[i]=GangZoneCreate(x-float(LWEditRadius[i]),y-float(LWEditRadius[i]),x+float(LWEditRadius[i]),y+float(LWEditRadius[i]));
            LWEditLabel[i]=RussianLabel("Зона заражения",0xE29A63FF,x,y,z+2.0,50.0,0);
        }
        DB_SelectNextRow(r);
    }
    DB_FreeResultSet(r);
    for(new p;p<MAX_PLAYERS;p++)if(Auth[p]&&Spawned[p])EditorMarks(p);
    return true;
}
stock EditorMarks(p) {
    new mark;
    for(new i;i<LWEditCount;i++){
        if(LWEditKind[i]==2&&mark<8){
            SetPlayerMapIcon(p,70+mark++,LWEditPos[i][0],LWEditPos[i][1],LWEditPos[i][2],52,0xB5E6ACFF,MAPICON_GLOBAL);
        }
        else if(LWEditKind[i]==3&&LWEditZone[i]!=INVALID_GANG_ZONE)GangZoneShowForPlayer(p,LWEditZone[i],0xD56B3533);
    }
    for(new n=mark;n<8;n++)RemovePlayerMapIcon(p,70+n);
}
stock EditorCancel(p) {
    new object=LWPreview[p];LWPreview[p]=INVALID_OBJECT_ID;
    if(IsValidPlayerObject(p,object)){CancelEdit(p);DestroyPlayerObject(p,object);}
    LWPreview[p]=INVALID_OBJECT_ID;
    LWPreviewID[p]=0;
}
stock bool:EditorAllowedModel(kind,model) {
    if(kind==0){
        for(new i;i<12;i++)if(LWPalette[i]==model)return true;
        return false;
    }
    if(kind==1)return model==400||model==468||model==470||model==482||model==495||model==422;
    return kind==2||kind==3;
}
stock bool:EditorPosition(p,kind,Float:x,Float:y,Float:z) {
    if(x!=x||y!=y||z!=z||x<-2950.0||x>2950.0||y<-2950.0||y>2950.0||z<-100.0||z>1000.0)return false;
    if(!IsPlayerInRangeOfPoint(p,25.0,x,y,z))return false;
    new Float:ground;
    if(!TerrainWalkable(x,y,ground)||floatabs(z-ground)>8.0)return false;
    if((kind==1||kind==2)&&floatabs(z-ground)>2.0)return false;
    return true;
}
stock bool:EditorPreview(p,kind,model,id=0,revision=0) {
    if(!LivingCanEdit(p)||!EditorAllowedModel(kind,model)||GetPlayerState(p)!=PLAYER_STATE_ONFOOT)return false;
    EditorCancel(p);
    TerminalClose(p);
    new Float:x,Float:y,Float:z,Float:a;
    GetPlayerPos(p,x,y,z);
    GetPlayerFacingAngle(p,a);
    x-=floatsin(a,degrees)*4.0;
    y+=floatcos(a,degrees)*4.0;
    new Float:ground;
    if(!TerrainWalkable(x,y,ground))return false;
    z=ground+0.5;
    LWPreview[p]=CreatePlayerObject(p,kind==0?model:kind==2?3243:1318,x,y,z,0.0,0.0,a,100.0);
    if(!IsValidPlayerObject(p,LWPreview[p]))return false;
    LWPreviewKind[p]=kind;
    LWPreviewModel[p]=model;
    LWPreviewID[p]=id;
    LWPreviewRevision[p]=revision;
    EditPlayerObject(p,LWPreview[p]);
    return true;
}
stock bool:EditorCommit(p,kind,model,Float:x,Float:y,Float:z,Float:rx,Float:ry,Float:rz,id=0,revision=0,bool:place=true) {
    if(rx!=rx||ry!=ry||rz!=rz||floatabs(rx)>3600.0||floatabs(ry)>3600.0||floatabs(rz)>3600.0)return false;
    if(!LivingCanEdit(p)||!EditorAllowedModel(kind,model)||(place&&!EditorPosition(p,kind,x,y,z))||!BeginPlayer(p))return false;
    new Float:ground;if(kind>0){if(!TerrainWalkable(x,y,ground))return Rollback();z=ground;}
    new q[650],vehicleStable;
    if(!id){
        if(Scalar("SELECT count(*) FROM lws_edits WHERE deleted=0;")>=128)return Rollback();
        if(kind==1&&Scalar("SELECT count(*) FROM vehicles WHERE destroyed=0 AND id NOT IN(SELECT vehicle_id FROM vehicle_garage WHERE parked=1);")>=ROAD_FLEET_LIMIT)return Rollback();
        if(kind==2&&Scalar("SELECT count(*) FROM lws_edits WHERE kind=2 AND deleted=0;")>=8)return Rollback();
        if(kind==3&&Scalar("SELECT count(*) FROM lws_edits WHERE kind=3 AND deleted=0;")>=16)return Rollback();
        if(kind==1){
            format(q,sizeof q,"INSERT INTO vehicles(model,x,y,z,angle,locked) VALUES(%d,%.5f,%.5f,%.5f,%.4f,1);",model,x,y,z+0.5,rz);
            if(!SQL(q))return Rollback();
            vehicleStable=Scalar("SELECT last_insert_rowid();");
            format(q,sizeof q,"INSERT INTO vehicle_security(vehicle_id) VALUES(%d);",vehicleStable);
            if(!SQL(q))return Rollback();
            format(q,sizeof q,"INSERT INTO vehicle_garage(vehicle_id) VALUES(%d);",vehicleStable);
            if(!SQL(q))return Rollback();
            format(q,sizeof q,"INSERT INTO vehicle_tuning(vehicle_id) VALUES(%d);",vehicleStable);
            if(!SQL(q))return Rollback();
            format(q,sizeof q,"INSERT INTO vehicle_mods(vehicle_id) VALUES(%d);",vehicleStable);
            if(!SQL(q))return Rollback();
        }
        new vehicle[24];
        if(vehicleStable)format(vehicle,sizeof vehicle,"%d",vehicleStable);
        else format(vehicle,sizeof vehicle,"NULL");
        format(q,sizeof q,"INSERT INTO lws_edits(owner_id,kind,model,x,y,z,rx,ry,rz,vehicle_id) VALUES(%d,%d,%d,%.5f,%.5f,%.5f,%.4f,%.4f,%.4f,%s);",Account[p],kind,model,x,y,z,rx,ry,rz,vehicle);
        if(!SQL(q))return Rollback();
    }
    else {
        if(kind==1)return Rollback();
        format(q,sizeof q,"UPDATE lws_edits SET x=%.5f,y=%.5f,z=%.5f,rx=%.4f,ry=%.4f,rz=%.4f,revision=revision+1 WHERE id=%d AND revision=%d AND kind=%d AND model=%d AND deleted=0;",x,y,z,rx,ry,rz,id,revision,kind,model);
        if(!SQL(q)||Scalar("SELECT changes();")!=1)return Rollback();
    }
    if(!CommitPlayer(p,"world_editor_place"))return Rollback();
    if(vehicleStable){
        format(q,sizeof q,"SELECT v.*,0 AS parked,0 AS odometer FROM vehicles v WHERE id=%d;",vehicleStable);
        new DBResult:r=DB_ExecuteQuery(Database,q);
        if(r&&DB_GetRowCount(r)){
            new v=CreateVehicle(model,x,y,z+0.5,rz,-1,-1,-1);
            if(v!=INVALID_VEHICLE_ID)LoadSpawnedCar(v,r);
        }
        if(r)DB_FreeResultSet(r);
    }
    return EditorLoadWorld();
}
stock bool:EditorDelete(p,id,revision) {
    if(!LivingCanEdit(p)||!BeginPlayer(p))return false;
    new q[300];
    format(q,sizeof q,"SELECT kind,COALESCE(vehicle_id,0) FROM lws_edits WHERE id=%d AND revision=%d AND deleted=0;",id,revision);
    new DBResult:r=DB_ExecuteQuery(Database,q);
    if(!r)return Rollback();
    if(!DB_GetRowCount(r)){
        DB_FreeResultSet(r);
        return Rollback();
    }
    new kind=DB_GetFieldInt(r,0),stable=DB_GetFieldInt(r,1),v=INVALID_VEHICLE_ID;
    DB_FreeResultSet(r);
    if(kind==1){
        format(q,sizeof q,"SELECT count(*) FROM vehicles WHERE id=%d AND owner_id IS NULL;",stable);
        if(Scalar(q)!=1)return Rollback();
        v=CarByID(stable);
        if(v!=INVALID_VEHICLE_ID&&(VehicleOccupied(v)||VehicleInWorkshop(v)||NightTrunkSpace(v)||FieldIsTowing(v)||VFleetCamp[v]))return Rollback();
    }
    format(q,sizeof q,"UPDATE lws_edits SET deleted=1,revision=revision+1 WHERE id=%d AND revision=%d AND deleted=0;",id,revision);
    if(!SQL(q)||Scalar("SELECT changes();")!=1)return Rollback();
    if(kind==1){
        format(q,sizeof q,"DELETE FROM vehicles WHERE id=%d AND owner_id IS NULL;",stable);
        if(!SQL(q)||Scalar("SELECT changes();")!=1)return Rollback();
    }
    if(!CommitPlayer(p,"world_editor_delete"))return Rollback();
    if(v!=INVALID_VEHICLE_ID){
        DestroyVehicle(v);
        VehicleID[v]=0;
    }
    return EditorLoadWorld();
}
public OnPlayerEditObject(playerid,playerobject,objectid,EDIT_RESPONSE:response,Float:fX,Float:fY,Float:fZ,Float:fRotX,Float:fRotY,Float:fRotZ) {
    if(!playerobject||objectid!=LWPreview[playerid])return 1;
    if(response==EDIT_RESPONSE_FINAL){
        new bool:ok=EditorCommit(playerid,LWPreviewKind[playerid],LWPreviewModel[playerid],fX,fY,fZ,fRotX,fRotY,fRotZ,LWPreviewID[playerid],LWPreviewRevision[playerid]);
        EditorCancel(playerid);
        Message(playerid,ok);
    }
    else if(response==EDIT_RESPONSE_CANCEL)EditorCancel(playerid);
    return 1;
}
