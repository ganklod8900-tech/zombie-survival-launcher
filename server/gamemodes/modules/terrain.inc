// One metre terrain field. Chunked to keep release entries bounded.
#define TERRAIN_CHUNKS 36
new File:TerrainFile[TERRAIN_CHUNKS];
stock bool:LoadTerrain() {
    for(new i;i<TERRAIN_CHUNKS;i++) {
        new path[64];format(path,sizeof path,"zs_terrain/%02d.bin",i);
        TerrainFile[i]=fopen(path,io_read);
        if(!TerrainFile[i] || flength(TerrainFile[i])!=2000000) {print("FATAL: missing or invalid one-metre terrain data. Update host files.");return false;}
    }
    return true;
}
stock CloseTerrain() {
    for(new i;i<TERRAIN_CHUNKS;i++) if(TerrainFile[i]) {fclose(TerrainFile[i]);TerrainFile[i]=File:0;}
}
stock bool:TerrainHeight(Float:x,Float:y,&Float:z) {
    if(x<=-2999.0 || x>=2999.0 || y<=-2999.0 || y>=2999.0) return false;
    new gx=floatround(x,floatround_tozero)+3000,gy=3000-floatround(y,floatround_tozero);
    new offset=2*(gy*6000+gx),chunk=offset/2000000;
    if(chunk<0 || chunk>=TERRAIN_CHUNKS || !TerrainFile[chunk]) return false;
    fseek(TerrainFile[chunk],offset%2000000,seek_start);
    new low=fgetchar(TerrainFile[chunk],false),high=fgetchar(TerrainFile[chunk],false);
    if(low<0 || high<0) return false;
    z=float(low+(high<<8))/100.0;
    return true;
}
stock bool:TerrainWalkable(Float:x,Float:y,&Float:z) {
    if(!TerrainHeight(x,y,z) || z<=0.5 || z>=600.0) return false;
    new Float:sample;
    for(new dx=-1;dx<=1;dx+=2) for(new dy=-1;dy<=1;dy+=2) {
        if(!TerrainHeight(x+float(dx),y+float(dy),sample) || floatabs(sample-z)>1.5) return false;
    }
    return true;
}
