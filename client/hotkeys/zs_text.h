// SA-MP R5-1 drawing addresses/layouts from BlastHack SAMP-API (MIT).
// Only call sites whose original instruction bytes match are redirected.
#ifndef ZS_TEXT_H
#define ZS_TEXT_H
#define COBJMACROS
#include <d3d9.h>
#include <d3dx9.h>
#include "zs_font.h"
#include "zs_ui.h"
#include "../graphics/zs_atmosphere.h"
#include "../graphics/zs_world.h"
#include "zs_graphics_status.h"

typedef void (__attribute__((thiscall)) *SampDraw)(void *);
static int text_bridge;

static int ui_prefix(const char *s) {
    if (!memcmp(s, "!ZST!", 5)) return 2; // tablet title
    if (!memcmp(s, "!ZSM!", 5)) return 3;
    if (!memcmp(s, "!ZSL!", 5)) return 4;
    if (!memcmp(s, "!ZSU!", 5)) return 1; // other mod labels
    return 0;
}

static const char *ui_label(const char *payload, unsigned *width) {
    int kind=ui_prefix(payload);
    if (!kind) return NULL;
    if (kind<3) return payload+5;
    int end=0;
    if (sscanf(payload+5,"%3u:%n",width,&end)!=1 || !end || *width<24 || *width>225) return NULL;
    return payload+5+end;
}
static int decode_ui(const char *text, wchar_t *result, int capacity) {
    unsigned width=0;
    const char *label=ui_label(text,&width);
    if (!label) return 0;
    int bytes=(int)strnlen(label,785);
    return MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,label,bytes,result,capacity);
}
static int ui_server(void) {
    static uintptr_t checked_net;
    static DWORD checked_at;
    static int enabled;
    uintptr_t net = pointer(samp + 0x26EB94);
    DWORD now = GetTickCount();
    if (net != checked_net || (DWORD)(now - checked_at) >= 250) {
        checked_net = net;
        checked_at = now;
        enabled = configured_server(net);
    }
    return enabled;
}

static void __attribute__((thiscall)) draw_textdraw_pool(void *object) {
    if (ui_server()) {
        sample_graphics_frame();
    } else {graphics_signal_at=0;clear_visual();clear_architecture();graphics_sample_started=0;if(route_active)toggle_route_benchmark();}
    ((SampDraw)(samp+0x1E830))(object);
}

static void __attribute__((thiscall)) draw_textdraw(void *object) {
    SampDraw original = (SampDraw)(samp + 0xB3480);
    const unsigned char *td = object;
    if (td && !memcmp(td,"!ZSA!",5) && ui_server()) {read_architecture((const char *)td);return;}
    if (td && !memcmp(td,"!ZSV!",5) && ui_server()) {read_world_signal((const char *)td);return;}
    if (td && !memcmp(td,"!ZSG!",5) && ui_server()) {read_graphics_signal((const char *)td);return;}
    if (td && !memcmp(td,"!ZSI!",5) && ui_server()) {
        acknowledge_hud((IDirect3DDevice9 *)pointer(samp+0x26EB40),(const char *)td+5);
        return;
    }
    if (td && !memcmp(td,"!ZSB!",5) && ui_server()) {
        float x,y;
        memcpy(&x,td+0x98B,4);memcpy(&y,td+0x98F,4);
        if (x>=0 && x<=640 && y>=0 && y<=448)
            draw_hud_bar((IDirect3DDevice9 *)pointer(samp+0x26EB40),(const char *)td+5,x,y);
        return;
    }
    if (!td || !ui_prefix((const char *)td) || !ui_server()) {
        original(object);
        return;
    }

    IDirect3DDevice9 *device = (IDirect3DDevice9 *)pointer(samp + 0x26EB40);
    uintptr_t fonts = pointer(samp + 0x26EB9C);
    if (!device) return;
    float x, y, size;
    DWORD rgba;
    memcpy(&x, td + 0x98B, 4);
    memcpy(&y, td + 0x98F, 4);
    memcpy(&size, td + 0x963, 4);
    memcpy(&rgba, td + 0x96B, 4);
    if (!(x >= 0 && x <= 640 && y >= 0 && y <= 448 && size > 0 && size < 2)) return;
    D3DVIEWPORT9 viewport;
    if (FAILED(IDirect3DDevice9_GetViewport(device, &viewport))) return;

    wchar_t line[320];
    int count = decode_ui((const char *)td, line, 320);
    if (!count) return;

    LONG px = (LONG)(viewport.X + x * viewport.Width / 640.0f);
    LONG py = (LONG)(viewport.Y + y * viewport.Height / 448.0f);
    RECT area = {px, py, viewport.X + viewport.Width, viewport.Y + viewport.Height};
    int kind=ui_prefix((const char *)td),lines=kind==4 ? 2 : 1;
    DWORD flags=DT_NOPREFIX|DT_END_ELLIPSIS|(lines==2 ? DT_WORDBREAK|DT_EDITCONTROL : DT_SINGLELINE);
    if (td[0x986]) {area.left = viewport.X; area.right = px; flags |= DT_RIGHT;}
    else if (kind>=3) {
        unsigned width=0;
        if (!ui_label((const char *)td,&width)) return;
        LONG edge=px+(LONG)(viewport.Width*width/640);
        if (edge<area.right) area.right=edge;
    }
    if (!(rgba & 0xFF000000u)) rgba |= 0xFF000000u;
    int title=kind==2;
    int pixels = (int)((8.0f + size * 27.0f + title * 2.0f) * viewport.Height / 448.0f);
    if (pixels < 10) pixels = 10;
    if (pixels > 60) pixels = 60;
    if (lines==2) area.bottom=py+pixels*3;
    if (draw_font_label(device, line, count, pixels, title, &area, td[0x986], rgba, lines)) return;

    // Use the client Unicode font if managed textures are unavailable.
    uintptr_t wrapper = fonts ? pointer(fonts + (size < 0.175f ? 4 : 0)) : 0;
    ID3DXFont *font = wrapper ? (ID3DXFont *)pointer(wrapper + 4) : 0;
    if (!font) return;
    RECT shadow = area;
    OffsetRect(&shadow, 1, 1);
    font->lpVtbl->DrawTextW(font, NULL, line, count, &shadow, flags, 0xD0141C22u);
    font->lpVtbl->DrawTextW(font, NULL, line, count, &area, flags, rgba);
}

static int tablet_visible(void) {
    uintptr_t net = pointer(samp+0x26EB94);
    if (!ui_server()) return 0;
    uintptr_t pools = pointer(net+990);
    uintptr_t draw_pool = pools ? pointer(pools+28) : 0;
    if (!draw_pool) return 0;
    // The tablet's marker is a player textdraw, in slots 2048 through 2303.
    int used[256];
    uintptr_t entries[256];
    if (!memory(draw_pool+2048*4, used, sizeof used) ||
        !memory(draw_pool+0x2400+2048*4, entries, sizeof entries)) return 0;
    for (unsigned i=0; i<256; ++i) {
        char prefix[5];
        if (used[i] && entries[i] && memory(entries[i], prefix, sizeof prefix) && ui_prefix(prefix)==2) return 1;
    }
    return 0;
}

static void __attribute__((thiscall)) draw_chat(void *chat) {
    uintptr_t input = pointer(samp+0x26EB84);
    if (!input || integer(input+5344) || !tablet_visible()) ((SampDraw)(samp+0x67E00))(chat);
}

static int redirect_call(uintptr_t address, const unsigned char expected[5], uintptr_t target) {
    unsigned char actual[5];
    DWORD old;
    if (!memory(address, actual, 5) || memcmp(actual, expected, 5)) return 0;
    if (!VirtualProtect((void *)address, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    uint32_t relative = (uint32_t)(target-address-5);
    memcpy((void *)(address+1), &relative, sizeof relative);
    FlushInstructionCache(GetCurrentProcess(), (void *)address, 5);
    VirtualProtect((void *)address, 5, old, &old);
    return 1;
}

// R5 calls the game's Render2dStuff immediately after the world passes.
// Preserve the original game draw even when no compatible depth is available.
static void __cdecl draw_world_before_gta_hud(void) {
    if (ui_server()) {
        IDirect3DDevice9 *device=(IDirect3DDevice9 *)pointer(samp+0x26EB40);
        if (!graphics_compare) draw_world_graphics(device);
        draw_atmosphere(device);
    }
    ((void (__cdecl *)(void))0x53E230)();
}

static int redirect_world_draw(void) {
    const unsigned char expected[]={0xBA,0x30,0xE2,0x53,0x00,0xFF,0xD2};
    unsigned char actual[sizeof expected];
    uintptr_t address=samp+0xC5005;
    DWORD old;
    if (!memory(address,actual,sizeof actual) || memcmp(actual,expected,sizeof expected) ||
        !VirtualProtect((void *)address,sizeof actual,PAGE_EXECUTE_READWRITE,&old)) return 0;
    uint32_t destination=(uint32_t)(uintptr_t)draw_world_before_gta_hud;
    memcpy((void *)(address+1),&destination,sizeof destination);
    FlushInstructionCache(GetCurrentProcess(),(void *)address,sizeof actual);
    VirtualProtect((void *)address,sizeof actual,old,&old);
    return 1;
}

// The window message is posted after subclassing. Both patches therefore
// execute on the render/window thread, between frames.
static void install_text_bridge(void) {
    const unsigned char text_call[5]={0xE8,0x2A,0x4C,0x09,0x00};
    const unsigned char chat_call[5]={0xE8,0x7A,0x23,0xFF,0xFF};
    text_bridge = redirect_call(samp+0x1E851,text_call,(uintptr_t)draw_textdraw);
    if (text_bridge) {
        redirect_call(samp+0x75A81,chat_call,(uintptr_t)draw_chat);
        const unsigned char pool_call[5]={0xE8,0xE7,0x97,0xF5,0xFF};
        if (graphics_profile<3) {
            graphics_post_hook=redirect_call(samp+0xC5044,pool_call,(uintptr_t)draw_textdraw_pool);
            graphics_world_hook=redirect_world_draw();
            if (!graphics_world_hook) graphics_grade_state=GRADE_HOOK;
        }
    }
    write_graphics_report(0,0);
}
#endif
