// Original silhouettes for Zombie Survival. Architecture is rendered beyond the
// playable lanes. Ordinary open.mp scenery supplies the nearby physical props.
#ifndef ZS_LANDMARKS_H
#define ZS_LANDMARKS_H
#define ARCH_MAX 8
#define ARCH_MESH_VERTICES 1296
static ZSVisual arch_points[ARCH_MAX];
static unsigned arch_count, arch_room, arch_power, arch_drawn_count;
static DWORD arch_seen, arch_drawn_at;
static char arch_source[380];

static void clear_architecture(void) {
    arch_count=arch_room=arch_power=arch_drawn_count=0;
    graphics_scene_room=graphics_scene_power=0;
    arch_seen=arch_drawn_at=0;
    arch_source[0]=0;
}
static int read_architecture(const char *text) {
    if (memcmp(text,"!ZSA!",5)) return 0;
    size_t len=strnlen(text,sizeof arch_source);
    if (len==sizeof arch_source) {clear_architecture();return 1;}
    if (!strcmp(text,arch_source)) {arch_seen=GetTickCount();return 1;}
    const char *scan=text+5;
    ZSVisual points[ARCH_MAX];
    unsigned n=0;
    int room,power;
    if (!visual_number(&scan,&room,',') || !visual_number(&scan,&power,';') ||
        room<0 || room>5 || power<0 || power>1) {clear_architecture();return 1;}
    while (*scan) {
        int k,x,y,z,a,scale;
        if (n==ARCH_MAX || !visual_number(&scan,&k,',') || !visual_number(&scan,&x,',') ||
            !visual_number(&scan,&y,',') || !visual_number(&scan,&z,',') ||
            !visual_number(&scan,&a,',') || !visual_number(&scan,&scale,';') ||
            k<1 || k>8 || abs(x)>=30000 || abs(y)>=30000 || z<0 || z>60000 ||
            a<0 || a>=360 || scale<6 || scale>16) {clear_architecture();return 1;}
        points[n++]=(ZSVisual){k,a,{x*.1f,y*.1f,z*.01f},scale*.1f};
    }
    memcpy(arch_source,text,len+1);
    memcpy(arch_points,points,n*sizeof points[0]);
    arch_count=n;
    arch_room=(unsigned)room;
    arch_power=(unsigned)power;
    graphics_scene_room=arch_room;graphics_scene_power=arch_power;
    arch_seen=GetTickCount();
    return 1;
}

typedef struct {
    ZSVisualVertex vertices[ARCH_MESH_VERTICES];
    unsigned count,opacity;
    ZSVec position;
    float sine,cosine,scale,day,wet;
} ZSMesh;

static DWORD architecture_colour(DWORD rgb,float shade,float wet) {
    float r=(float)((rgb>>16)&255),g=(float)((rgb>>8)&255),b=(float)(rgb&255);
    r=r*shade*(1.f-wet*.12f);
    g=g*shade*(1.f-wet*.07f);
    b=b*shade+wet*7.f;
    return 0xff000000u|((DWORD)fminf(r,255.f)<<16)|((DWORD)fminf(g,255.f)<<8)|(DWORD)fminf(b,255.f);
}
static ZSVisualVertex architecture_vertex(const ZSMesh *mesh,ZSVec p,DWORD rgb) {
    ZSVec position={mesh->position.x+(p.x*mesh->cosine-p.y*mesh->sine)*mesh->scale,
                    mesh->position.y+(p.x*mesh->sine+p.y*mesh->cosine)*mesh->scale,
                    mesh->position.z+p.z*mesh->scale};
    return visual_vertex(position,rgb);
}
static void architecture_face(ZSMesh *mesh,ZSVec a,ZSVec b,ZSVec c,DWORD rgb,float illumination) {
    if (mesh->count+3>ARCH_MESH_VERTICES) return;
    float ux=b.x-a.x,uy=b.y-a.y,uz=b.z-a.z,vx=c.x-a.x,vy=c.y-a.y,vz=c.z-a.z;
    float nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
    float norm=sqrtf(nx*nx+ny*ny+nz*nz);
    float nx_world=nx*mesh->cosine-ny*mesh->sine,ny_world=nx*mesh->sine+ny*mesh->cosine;
    float sun=norm>.0001f ? fabsf((nx_world*.44f-ny_world*.36f+nz*.80f)/norm) : .3f;
    DWORD color=(architecture_colour(rgb,illumination*mesh->day*(.85f+.19f*sun),mesh->wet)&0x00FFFFFFu)|(mesh->opacity<<24);
    mesh->vertices[mesh->count++]=architecture_vertex(mesh,a,color);
    mesh->vertices[mesh->count++]=architecture_vertex(mesh,b,color);
    mesh->vertices[mesh->count++]=architecture_vertex(mesh,c,color);
}
static void architecture_quad(ZSMesh *mesh,ZSVec a,ZSVec b,ZSVec c,ZSVec d,DWORD m,float light) {
    architecture_face(mesh,a,b,c,m,light);
    architecture_face(mesh,a,c,d,m,light);
}
static void architecture_box(ZSMesh *m,float x,float y,float z,float w,float d,float h,DWORD color) {
    ZSVec a={x,y,z},b={x+w,y,z},c={x+w,y+d,z},e={x,y+d,z};
    ZSVec f={x,y,z+h},g={x+w,y,z+h},i={x+w,y+d,z+h},j={x,y+d,z+h};
    architecture_quad(m,f,g,i,j,color,1.11f);
    architecture_quad(m,a,b,g,f,color,.96f);
    architecture_quad(m,b,c,i,g,color,.79f);
    architecture_quad(m,c,e,j,i,color,.74f);
    architecture_quad(m,e,a,f,j,color,.87f);
    architecture_quad(m,e,c,b,a,color,.58f);
}
static void architecture_roof(ZSMesh *m,float w,float d,float z,float rise,DWORD color) {
    ZSVec a={-w,-d,z},b={w,-d,z},c={w,d,z},e={-w,d,z},f={0,-d,z+rise},g={0,d,z+rise};
    architecture_quad(m,a,f,g,e,color,1.03f);
    architecture_quad(m,f,b,c,g,color,.84f);
    architecture_face(m,a,b,f,color,.7f);
    architecture_face(m,e,g,c,color,.73f);
}
static void architecture_brace(ZSMesh *m,ZSVec a,ZSVec b,float radius,DWORD color) {
    float dx=b.x-a.x,dy=b.y-a.y,dz=b.z-a.z;
    float length=sqrtf(dx*dx+dy*dy+dz*dz);
    if (length<.01f) return;
    float horiz=sqrtf(dx*dx+dy*dy);
    ZSVec side=horiz>.001f?(ZSVec){-dy/horiz,dx/horiz,0}:(ZSVec){1,0,0};
    ZSVec up={dy*side.z-dz*side.y,dz*side.x-dx*side.z,dx*side.y-dy*side.x};
    up=(ZSVec){up.x/length,up.y/length,up.z/length};
    ZSVec va[4],vb[4];
    for (unsigned i=0;i<4;i++) {
        float x=i<2?-radius:radius,y=(i==0||i==3)?-radius:radius;
        va[i]=visual_offset(visual_offset(a,side,x),up,y);
        vb[i]=visual_offset(visual_offset(b,side,x),up,y);
    }
    for (unsigned i=0;i<4;i++) {
        unsigned next=(i+1)%4;
        architecture_quad(m,va[i],va[next],vb[next],vb[i],color,.78f+.08f*i);
    }
}
static void architecture_tree(ZSMesh *m,float x,float y,float height,int detail) {
    architecture_box(m,x-.23f,y-.25f,0,.46f,.50f,height*.55f,0x5f5540);
    for (int level=0;level<(detail?3:2);level++) {
        float r=height*(.24f-level*.046f),base=height*(.21f+level*.21f);
        ZSVec e={x,y,base+height*.46f};
        for (int i=0;i<6;i++) {
            float a=i*1.04719755f,b=(i+1)*1.04719755f;
            ZSVec v={x+cosf(a)*r,y+sinf(a)*r,base};
            ZSVec w={x+cosf(b)*r,y+sinf(b)*r,base};
            architecture_face(m,v,w,e,0x526749,.70f+.069f*i);
        }
    }
}

static void build_architecture(ZSMesh *m,int kind,int detail) {
    const DWORD steel=0x536775, rust=0x996749, timber=0x8a7359, sand=0xb18e68;
    switch (kind) {
    case 1: // Fortified neighbourhood lookout, boarded apartment facade.
        architecture_box(m,-5,-2,0,10,4,4.3f,0x9e8068);
        architecture_box(m,-5.3f,-2.3f,4.3f,10.6f,4.6f,.48f,0x514842);
        architecture_box(m,-1.5f,-1.2f,4.78f,3.2f,2.8f,2.1f,timber);
        architecture_roof(m,2,1.9f,6.9f,.65f,steel);
        for (int i=0;i<3;i++) {
            float x=-3.9f+i*3.1f;
            architecture_box(m,x,-2.08f,1.5f,1.55f,.1f,1.5f,0x3e3936);
            if (detail) for (int board=0;board<3;board++)
                architecture_box(m,x-.11f,-2.20f,1.56f+.46f*board,1.79f,.16f,.27f,timber);
        }
        break;
    case 2: // Tall port crane with a moving-load silhouette and container base.
        for (int side=-1;side<=1;side+=2) {
            architecture_box(m,2.5f*side-.36f,-1.1f,0,.72f,2.2f,14.2f,steel);
            if (detail) for (int level=0;level<3;level++) {
                float z=level*4.3f;
                architecture_brace(m,(ZSVec){side*2.5f,-1.15f,z},(ZSVec){-side*2.5f,-1.15f,z+4.3f},.13f,rust);
            }
        }
        architecture_box(m,-4.3f,-1.1f,13,16.8f,2.25f,.87f,rust);
        architecture_box(m,-1.3f,-1.75f,13.84f,2.35f,3.1f,1.8f,steel);
        architecture_brace(m,(ZSVec){0,0,16.9f},(ZSVec){12.2f,0,13.7f},.16f,steel);
        architecture_brace(m,(ZSVec){0,0,16.9f},(ZSVec){-4.1f,0,13.7f},.16f,steel);
        architecture_brace(m,(ZSVec){10.4f,-.1f,13.5f},(ZSVec){10.4f,-.1f,6.3f},.043f,0x424348);
        if (detail) architecture_box(m,9.9f,-.5f,6.12f,1,1,.24f,0x5e5450);
        architecture_box(m,-4.1f,-4.3f,0,7.1f,2.45f,2.7f,0x687175);
        break;
    case 3: // A closed motel arcade with a broken rooftop marquee.
        architecture_box(m,-6,-2.4f,0,12,5,6.2f,0x98918f);
        architecture_box(m,-6.2f,-2.8f,2.7f,12.4f,1.3f,.32f,0x795a66);
        architecture_box(m,-5,-2.37f,6.2f,10,.48f,1.5f,0x6f4055);
        for (int i=0;i<4;i++) {
            float x=-5.35f+i*2.85f;
            architecture_box(m,x,-2.52f,3.36f,1.65f,.12f,1.44f,0x494853);
            if (detail) {
                architecture_box(m,x+.69f,-2.66f,3.23f,.10f,.14f,1.72f,0x726978);
                architecture_box(m,x+.71f,-2.9f,0,.49f,.49f,2.7f,0x797376);
            }
        }
        architecture_box(m,-2.9f,-2.95f,6.53f,5.6f,.21f,.44f,0x8e617b);
        break;
    case 4: // Sawmill high roof, chimney and timber stacks.
        architecture_box(m,-5,-3,0,10,7,4.0f,timber);
        architecture_roof(m,5.35f,4.12f,3.98f,2.05f,steel);
        architecture_box(m,3,1.4f,3,1.14f,1.35f,5.6f,rust);
        architecture_box(m,-2.34f,-3.06f,.16f,4.6f,.11f,3.45f,0x4c4b3d);
        if (detail) for (int i=0;i<4;i++) architecture_box(m,-5.1f+i*.54f,-4.8f,.18f,.48f,3.4f,.85f,timber);
        break;
    case 5: // Desert relay tower and its concrete maintenance hut.
        architecture_box(m,-2.2f,-2.8f,0,4.4f,4.6f,2.5f,sand);
        architecture_box(m,-2.5f,-3,2.5f,5,5,.23f,0x817057);
        for (int side=-1;side<=1;side+=2) {
            architecture_brace(m,(ZSVec){side*2,0,0},(ZSVec){side*.35f,0,15},.17f,steel);
            if (detail) for (int i=0;i<4;i++)
                architecture_brace(m,(ZSVec){side*(1.8f-i*.3f),0,3.f*i},(ZSVec){-side*(1.65f-i*.29f),0,3.f*i+3.f},.087f,rust);
        }
        architecture_brace(m,(ZSVec){0,0,14},(ZSVec){0,0,19.4f},.13f,steel);
        architecture_box(m,-2.2f,-.19f,14.3f,4.4f,.38f,.36f,rust);
        architecture_box(m,-1.4f,-.12f,17.9f,2.8f,.24f,.2f,steel);
        break;
    case 6:
        architecture_tree(m,-3.9f,-1,8.7f,detail);
        architecture_tree(m,1.9f,-2.9f,10.4f,detail);
        if (detail) architecture_tree(m,.2f,3.4f,6.6f,detail);
        break;
    case 7: // An evacuation canopy, railings and a shuttered service booth.
        architecture_box(m,-3.6f,-1.6f,0,7.2f,3.2f,.26f,steel);
        architecture_box(m,-3.1f,-1.42f,0,.37f,.37f,3.4f,rust);
        architecture_box(m,2.67f,-1.42f,0,.37f,.37f,3.4f,rust);
        architecture_box(m,-3.7f,-1.81f,3.3f,7.4f,3.65f,.34f,steel);
        architecture_box(m,1.4f,-.1f,.25f,1.9f,1.46f,2.3f,timber);
        if (detail) architecture_box(m,1.48f,-.16f,1.4f,1.71f,.07f,.71f,0x534f4c);
        break;
    case 8:
        architecture_box(m,-5.4f,-2.8f,0,10.8f,5.6f,4.2f,steel);
        architecture_roof(m,5.7f,3.1f,4.15f,1.36f,rust);
        architecture_box(m,-3.7f,-2.91f,.35f,4.75f,.18f,2.96f,0x4b4b46);
        if (detail) for (int i=0;i<6;i++) architecture_box(m,-3.67f,-3.04f,.42f+i*.47f,4.69f,.15f,.18f,0x6c6461);
        break;
    }
}

static int draw_architecture(IDirect3DDevice9 *device,ZSVec camera) {
    arch_drawn_count=0;
    if ((graphics_disabled&FX_ARCHITECTURE) || arch_room || GetTickCount()-arch_seen>1600) return 0;
    IDirect3DDevice9_SetRenderState(device,D3DRS_ZWRITEENABLE,TRUE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ALPHABLENDENABLE,FALSE);
    ZSMesh mesh;
    for (unsigned i=0;i<arch_count;i++) {
        const ZSVisual *item=&arch_points[i];
        float dx=camera.x-item->p.x,dy=camera.y-item->p.y,distance=dx*dx+dy*dy;
        float cutoff=graphics_profile==2?310.f:230.f;
        if (distance<64.f || distance>cutoff*cutoff) continue;
        if (item->kind==6 && ((graphics_disabled&FX_VEGETATION) || (graphics_profile==0 && i%2))) continue;
        float metres=sqrtf(distance);
        float opacity=fminf(1.f,fminf((metres-8.f)/10.f,(cutoff-metres)/35.f));
        if (opacity<=0.f) continue;
        mesh.count=0;mesh.opacity=(unsigned)(opacity*255.f);
        mesh.position=item->p;
        mesh.scale=item->size;
        float radians=item->angle*.01745329252f;
        mesh.sine=sinf(radians);mesh.cosine=cosf(radians);
        mesh.day=(graphics_hour>=21||graphics_hour<6)?.58f:graphics_hour>=18?.81f:1.f;
        mesh.day*=1.f-.22f*fminf(distance/(cutoff*cutoff),1.f);
        mesh.wet=visual_wet/9.f;
        build_architecture(&mesh,item->kind,distance<(graphics_profile==2?8700.f:3600.f) && graphics_profile>0);
        IDirect3DDevice9_SetRenderState(device,D3DRS_ZWRITEENABLE,mesh.opacity==255);
        IDirect3DDevice9_SetRenderState(device,D3DRS_ALPHABLENDENABLE,mesh.opacity!=255);
        if (mesh.count && SUCCEEDED(IDirect3DDevice9_DrawPrimitiveUP(device,D3DPT_TRIANGLELIST,mesh.count/3,mesh.vertices,sizeof mesh.vertices[0])))
            arch_drawn_count++;
    }
    IDirect3DDevice9_SetRenderState(device,D3DRS_ZWRITEENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ALPHABLENDENABLE,TRUE);
    if (arch_drawn_count) arch_drawn_at=GetTickCount();
    return (int)arch_drawn_count;
}
#endif
