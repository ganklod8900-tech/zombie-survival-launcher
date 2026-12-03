// Authored street shoulders. The centres stay clear for cars and NPCs.
enum E_STREET { Float:StreetX, Float:StreetY, Float:StreetHeading, StreetRegion };
new const StreetScene[][E_STREET]={
    {2480.0,-1730.0,180.0,REGION_LS}, {2462.0,-1749.0,90.0,REGION_LS},
    {2418.0,-1750.0,90.0,REGION_LS}, {2480.0,-1782.0,90.0,REGION_LS},
    {2231.0,-1729.0,90.0,REGION_LS}, {2039.0,-1733.0,90.0,REGION_LS},
    {-1830.0,-140.0,0.0,REGION_SF}, {-1949.0,-480.0,0.0,REGION_SF},
    {-2144.0,-610.0,90.0,REGION_SF},
    {2025.0,942.0,180.0,REGION_LV}, {2171.0,935.0,90.0,REGION_LV},
    {2200.0,1665.0,90.0,REGION_LV}, {2358.0,2140.0,90.0,REGION_LV},
    {-710.0,950.0,90.0,REGION_DESERT}, {65.0,1175.0,90.0,REGION_DESERT},
    {688.0,1937.0,90.0,REGION_DESERT},
    {-2104.0,-2540.0,180.0,REGION_RURAL}, {-2125.0,-2407.0,90.0,REGION_RURAL},
    {-2201.0,-2350.0,90.0,REGION_RURAL}, {-2213.0,-2244.0,45.0,REGION_RURAL},
    {2324.0,-1729.0,90.0,REGION_LS}, {2168.0,-1728.0,90.0,REGION_LS},
    {-1678.0,80.0,0.0,REGION_SF}, {-1517.0,929.0,90.0,REGION_SF},
    {1720.0,1440.0,0.0,REGION_LV}, {1757.0,2059.0,90.0,REGION_LV},
    {315.0,2490.0,90.0,REGION_DESERT}, {-565.0,2570.0,90.0,REGION_DESERT},
    {-2050.0,-1710.0,0.0,REGION_RURAL}, {-2370.0,-2180.0,0.0,REGION_RURAL}
};

// Rebuild the lighting on the first blocks. The replacement poles are streamed
// as ordinary scene props, so cleared blocks have real gaps between fixtures.
new bool:GroveLightsReplaced[MAX_PLAYERS];

// A small cross-section confirms the anchor is on usable ground and not the
// roof of a building next to the street.
stock bool:StreetSceneGround(s,&Float:z) {
    return TerrainWalkable(StreetScene[s][StreetX],StreetScene[s][StreetY],z);
}
stock ReplaceGroveLamps(p) {
    if(GroveLightsReplaced[p] || IsPlayerNPC(p)) return 0;
    GroveLightsReplaced[p]=true;
    new const models[]={1226,1231,1232,1290,1294,1297,1298};
    for(new s;s<4;s++) {
        new Float:z;
        if(!StreetSceneGround(s,z)) continue;
        for(new m;m<sizeof models;m++) RemoveBuildingForPlayer(p,models[m],StreetScene[s][StreetX],StreetScene[s][StreetY],z,20.0);
    }
    return 1;
}

stock StreetShoulder(p,model,Float:x,Float:y,Float:z,Float:dz,Float:angle,Float:draw=175.0) {
    new Float:ground;
    if(WasteCount[p]>=WASTE_OBJECTS || !TerrainWalkable(x,y,ground) || floatabs(ground-z)>1.7 ||
        CampBoundaryXY(x,y)>=0 || !RoadSceneryClear(x,y,ground,5.5)) return 0;
    new obj=CreatePlayerObject(p,model,x,y,ground+dz,0.0,0.0,angle,draw);
    if(!IsValidPlayerObject(p,obj)) return 0;
    WasteObjects[p][WasteCount[p]++]=obj;
    return 1;
}
// Each roadside scene has one recognisable silhouette across the street.
stock StreetLandmark(p,s,region,Float:x,Float:y,Float:z,Float:a) {
    new Float:dx=floatsin(a,degrees),Float:dy=floatcos(a,degrees);
    new Float:edgeX=x+dy*17.8,Float:edgeY=y-dx*17.8;
    new const regional[5][3]={{3243,2938,1442},{2932,3577,1421},{1257,2938,1280},
        {3265,1237,1217},{3243,839,1432}};
    new model=regional[region][s%3];
    // Shutters sit vertically at a shuttered checkpoint or shop frontage.
    new Float:rise=model==2938?1.25:model==2932?1.2:0.35;
    StreetShoulder(p,model,edgeX,edgeY,z,rise,a+90.0);
    StreetShoulder(p,1264,edgeX+dx*3.3,edgeY+dy*3.3,z,0.27,a+24.0,95.0);
    StreetShoulder(p,region==REGION_RURAL?685:1421,edgeX-dx*3.3,edgeY-dy*3.3,z,0.45,a,135.0);
    if(region==REGION_LS || region==REGION_RURAL) {
        StreetShoulder(p,800,x-dy*19.4+dx*4.0,y+dx*19.4+dy*4.0,z,0.17,a,125.0);
        StreetShoulder(p,800,x-dy*19.4-dx*4.6,y+dx*19.4-dy*4.6,z,0.17,a+23.0,125.0);
    }
}

#define GROVE_SCENE_PAGE 78
new const GroveStops[]={0,1,2};
new const GroveStopNames[][]={"Южные ворота","Перекрёсток эвакуации","Западный двор"};
new const GroveStopDirections[][]={"Камера на юг, в сторону дороги","Камера на запад, вдоль улицы","Камера на восток, к перекрёстку"};

stock StreamStreetScenes(p,Float:px,Float:py,Float:pz) {
    new const props[5][4]={{1459,1264,800,1447},{3577,1264,1370,1425},{12957,1264,1459,1257},
        {839,1264,3265,1238},{654,1442,685,1459}};
    for(new s;s<sizeof StreetScene;s++) {
        new Float:x=StreetScene[s][StreetX],Float:y=StreetScene[s][StreetY],Float:z;
        if((px-x)*(px-x)+(py-y)*(py-y)>230.0*230.0 || !StreetSceneGround(s,z) || floatabs(z-pz)>23.0) continue;
        new region=StreetScene[s][StreetRegion];
        new Float:a=StreetScene[s][StreetHeading],Float:dx=floatsin(a,degrees),Float:dy=floatcos(a,degrees);
        StreetLandmark(p,s,region,x,y,z,a);
        if(s%3!=2 && region!=REGION_DESERT && region!=REGION_RURAL) {
            new pole=region==REGION_LV?3460:1294;
            StreetShoulder(p,pole,x+dy*10.4,y-dx*10.4,z,0.0,a,165.0);
        }
        for(new side=-1;side<=1;side+=2) {
            new Float:sx=x+dy*float(side)*12.5,Float:sy=y-dx*float(side)*12.5;
            StreetShoulder(p,props[region][0],sx,sy,z,region==REGION_RURAL?0.0:0.6,a);
            StreetShoulder(p,props[region][1],sx+dx*4.5,sy+dy*4.5,z,0.34,a+21.0,105.0);
            StreetShoulder(p,props[region][2],sx-dx*5.4,sy-dy*5.4,z,0.23,a+36.0,135.0);
            StreetShoulder(p,props[region][3],sx-dx*9.4,sy-dy*9.4,z,0.75,a);
        }
    }
}
