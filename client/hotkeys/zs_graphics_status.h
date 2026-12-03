#ifndef ZS_GRAPHICS_STATUS_H
#define ZS_GRAPHICS_STATUS_H

static wchar_t graphics_report_file[MAX_PATH];
static int graphics_post_hook, graphics_world_hook;
static DWORD graphics_sample_started;
static unsigned graphics_sample_frames, graphics_last_frame;
static unsigned short graphics_frame_bins[101];

static void write_graphics_report(unsigned fps,unsigned p95) {
    if (!graphics_report_file[0]) return;
    DWORD attrs=GetFileAttributesW(graphics_report_file);
    if (attrs!=INVALID_FILE_ATTRIBUTES && (attrs&FILE_ATTRIBUTE_REPARSE_POINT)) return;
    DWORD now=GetTickCount();
    char report[256];
    int size=snprintf(report,sizeof report,
        "preset=%u\npost_hook=%d\nworld_hook=%d\nshader=%d\nstreet=%d\nfps=%u\np95_ms=%u\nreason=%u\nshader_profile=%d\ncompare=%d\n",
        graphics_profile,graphics_post_hook,graphics_world_hook,
        atmosphere_drawn_at && now-atmosphere_drawn_at<2100,
        world_drawn_at && now-world_drawn_at<2100,fps,p95,graphics_grade_state,graphics_shader_profile,graphics_compare);
    if (size<=0 || size>=(int)sizeof report) return;
    HANDLE file=CreateFileW(graphics_report_file,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file==INVALID_HANDLE_VALUE) return;
    DWORD written;
    WriteFile(file,report,(DWORD)size,&written,NULL);
    CloseHandle(file);
}

static void sample_graphics_frame(void) {
    DWORD now=GetTickCount(),elapsed=now-graphics_sample_started;
    if (!graphics_sample_started || GetForegroundWindow()!=game_window || elapsed>15000) {
        graphics_sample_started=graphics_last_frame=now;
        graphics_sample_frames=0;
        memset(graphics_frame_bins,0,sizeof graphics_frame_bins);
        return;
    }
    unsigned frame_ms=now-graphics_last_frame;
    graphics_last_frame=now;
    graphics_frame_bins[frame_ms>100?100:frame_ms]++;
    graphics_sample_frames++;
    if (elapsed<4000) return;
    unsigned selected=(graphics_sample_frames*95u+99u)/100u,sum=0,p95=0;
    for (;p95<100;p95++) {
        sum+=graphics_frame_bins[p95];
        if (sum>=selected) break;
    }
    write_graphics_report((1000u*graphics_sample_frames+elapsed/2u)/elapsed,p95);
    graphics_sample_started=now;
    graphics_sample_frames=0;
    memset(graphics_frame_bins,0,sizeof graphics_frame_bins);
}
#endif
