#ifndef ZS_SCENE_LIGHTING_H
#define ZS_SCENE_LIGHTING_H
// Bounded world-relative cloud banks and local, depth-tested room lighting.
static void draw_weather_sky(IDirect3DDevice9 *device,ZSVec camera,ZSVec camera_right,ZSVec camera_up,float clock) {
    if (!arch_seen || GetTickCount()-arch_seen>1550 || arch_room || (graphics_disabled&FX_SKY) ||
        graphics_profile<1 || !graphics_strength) return;
    int storm=graphics_weather==8 || graphics_weather==16;
    int fog=graphics_weather==9 || graphics_weather==15 || graphics_weather==19;
    int dusk=graphics_hour==18 || graphics_hour==19 || graphics_hour==6;
    int night=graphics_hour>=21 || graphics_hour<6;
    DWORD tint=storm?0x0077818cu:fog?0x00b1bdc3u:dusk?0x00f4bc8fu:night?0x006c809eu:0x00dfdfd7u;
    float x=floorf(camera.x/190.f)*190.f,y=floorf(camera.y/190.f)*190.f;
    int radius=graphics_profile==2?2:1;
    for (int gy=-radius;gy<=radius;gy++) for (int gx=-radius;gx<=radius;gx++) {
        float px=x+gx*190.f,py=y+gy*190.f;
        float pattern=sinf(px*.014f+py*.019f),phase=clock*.018f+(pattern+1.f)*.5f;
        phase-=floorf(phase);
        ZSVec spot={px+phase*94.f,py+pattern*54.f,210.f+(pattern+1.f)*23.f};
        float dx=spot.x-camera.x,dy=spot.y-camera.y,dist=dx*dx+dy*dy;
        if (dist<95.f*95.f || dist>440.f*440.f) continue;
        float presence=sinf(phase*3.1415927f);
        float range=fminf(1.f,(440.f-sqrtf(dist))/50.f)*fminf(1.f,(sqrtf(dist)-95.f)/45.f);
        DWORD alpha=(DWORD)((storm?108.f:fog?63.f:night?36.f:48.f)*presence*range*graphics_strength/100.f);
        visual_disk(device,spot,camera_right,camera_up,86.f+(pattern+1.f)*24.f,storm?15.f:29.f,(alpha<<24)|tint);
        if (storm) {
            spot.z+=15.f;
            visual_disk(device,spot,camera_right,camera_up,93.f,15.f,((alpha/3)<<24)|0x009eabba);
        }
    }
    if (!(graphics_disabled&FX_ARCHITECTURE)) for (unsigned i=0;i<arch_count;i++) {
        const ZSVisual *item=&arch_points[i];
        if (item->kind!=4 && item->kind!=2) continue;
        float dx=item->p.x-camera.x,dy=item->p.y-camera.y;
        if (dx*dx+dy*dy<55.f*55.f || dx*dx+dy*dy>260.f*260.f) continue;
        for (int layer=0;layer<(graphics_profile==2?3:2);layer++) {
            float life=clock*.12f+layer*.34f;
            life-=floorf(life);
            ZSVec plume=item->p;
            plume.x+=(item->kind==4?3.5f:0.f)+life*12.f;
            plume.z+=8.f+life*15.f;
            DWORD alpha=(DWORD)((1.f-life)*45.f*graphics_strength/100.f);
            visual_disk(device,plume,camera_right,camera_up,2.4f+life*4.f,2.9f+life*3.f,(alpha<<24)|0x00889191u);
        }
    }

}
static void draw_room_lighting(IDirect3DDevice9 *device,ZSVec camera_right,ZSVec camera_up) {
    if (!arch_room || !arch_seen || GetTickCount()-arch_seen>1550 || graphics_profile<1 || !graphics_strength) return;
    static const DWORD room_colors[]={0,0x00c2ead5u,0x00e4e9cau,0x009ebbdfu,0x00ff947bu,0x00f5d19cu};
    static const ZSVec room_lights[][3]={
        {{0,0,0}},
        {{991,1003,300.04f},{1007,1013,300.04f},{999.4f,1018.4f,300.04f}},
        {{993,1006,300.04f},{1008,1015,300.04f},{1000,1019,300.04f}},
        {{994,1003,300.04f},{1004,1014,300.04f},{999.4f,1018.4f,300.04f}},
        {{995,1001,300.04f},{1006,1009,300.04f},{999.4f,1018.4f,300.04f}}
    };
    const ZSVec across={1,0,0},along={0,1,0};
    const unsigned count=arch_room==5?2:3;
    DWORD color=arch_power?room_colors[arch_room]:0x00db664eu;
    DWORD alpha=(DWORD)((arch_power?138.f:63.f)*graphics_strength/100.f);
    if (arch_room==5 && !arch_count) return;
    IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_ONE);
    for (unsigned i=0;i<count;i++) {
        if (!arch_power && i+1<count) continue;
        ZSVec floor=arch_room==5?arch_points[0].p:room_lights[arch_room][i];
        if (arch_room==5) {
            floor.x-=i*6.2f;
            floor.z-=.59f;
        }
        ZSVec fixture=floor;
        fixture.z+=arch_room==5?3.2f:4.1f;
        visual_disk(device,floor,across,along,arch_power?4.9f:2.5f,arch_power?5.6f:2.8f,(alpha<<24)|color);
        visual_disk(device,fixture,camera_right,camera_up,.92f,.17f,(alpha<<24)|color);
        if (graphics_profile==2 && arch_power) {
            fixture.z-=.23f;
            visual_disk(device,fixture,camera_right,camera_up,1.63f,.58f,((alpha/4u)<<24)|color);
        }
    }
    IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
}
#endif
