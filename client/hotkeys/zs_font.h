// Unicode UI labels use Windows Segoe UI rendered to managed D3D9 textures.
#ifndef ZS_FONT_H
#define ZS_FONT_H

#define ZS_FONT_CACHE 96
typedef struct {
    wchar_t text[320];
    int count, pixels, weight, limit, lines, width, height, texture_width, texture_height;
    unsigned used;
    IDirect3DTexture9 *texture;
} ZS_FontTile;
static ZS_FontTile font_tiles[ZS_FONT_CACHE];
static IDirect3DDevice9 *font_device;
static unsigned font_use;

static int texture_extent(int pixels) {
    int result = 1;
    while (result < pixels) result *= 2;
    return result;
}

static int make_font_tile(IDirect3DDevice9 *device, ZS_FontTile *tile, const wchar_t *text,
                          int count, int pixels, int weight, int limit, int lines) {
    int result = 0;
    HDC dc = CreateCompatibleDC(NULL);
    HFONT font = CreateFontW(-pixels, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                            DEFAULT_PITCH, L"Segoe UI");
    HGDIOBJ previous_font = NULL, previous_bitmap = NULL;
    HBITMAP bitmap = NULL;
    IDirect3DTexture9 *texture = NULL;
    if (!dc || !font) goto done;
    previous_font = SelectObject(dc, font);
    SIZE extent;
    if (!GetTextExtentPoint32W(dc, text, count, &extent)) goto done;
    int width = extent.cx + 3 < limit ? extent.cx + 3 : limit;
    int height = (extent.cx + 3>limit ? lines : 1)*extent.cy + 3;
    if (width < 4 || height < 4) goto done;
    int tw = texture_extent(width), th = texture_extent(height);
    BITMAPINFO info = {0};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = tw;
    info.bmiHeader.biHeight = -th;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    uint32_t *bitmap_pixels = NULL;
    bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&bitmap_pixels, NULL, 0);
    if (!bitmap || !bitmap_pixels) goto done;
    previous_bitmap = SelectObject(dc, bitmap);
    memset(bitmap_pixels, 0, (size_t)tw * th * sizeof(*bitmap_pixels));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    RECT area = {0, 0, width, height};
    UINT layout=lines==2 ? DT_WORDBREAK|DT_EDITCONTROL : DT_SINGLELINE;
    if (!DrawTextW(dc, text, count, &area, layout | DT_NOPREFIX | DT_END_ELLIPSIS)) goto done;
    GdiFlush();

    if (FAILED(IDirect3DDevice9_CreateTexture(device, tw, th, 1, 0, D3DFMT_A8R8G8B8,
                                             D3DPOOL_MANAGED, &texture, NULL))) goto done;
    D3DLOCKED_RECT locked;
    if (FAILED(IDirect3DTexture9_LockRect(texture, 0, &locked, NULL, 0))) goto done;
    for (int y = 0; y < th; y++) {
        uint32_t *row = (uint32_t *)((char *)locked.pBits + y * locked.Pitch);
        for (int x = 0; x < tw; x++) row[x] = 0xFFFFFFu | ((bitmap_pixels[y * tw + x] & 255u) << 24);
    }
    IDirect3DTexture9_UnlockRect(texture, 0);
    if (tile->texture) IDirect3DTexture9_Release(tile->texture);
    *tile = (ZS_FontTile){.count=count,.pixels=pixels,.weight=weight,.limit=limit,.lines=lines,
                          .width=width,.height=height,.texture_width=tw,.texture_height=th,.texture=texture};
    memcpy(tile->text, text, (size_t)count * sizeof(*text));
    texture = NULL;
    result = 1;
done:
    if (texture) IDirect3DTexture9_Release(texture);
    if (previous_bitmap) SelectObject(dc, previous_bitmap);
    if (previous_font) SelectObject(dc, previous_font);
    if (bitmap) DeleteObject(bitmap);
    if (font) DeleteObject(font);
    if (dc) DeleteDC(dc);
    return result;
}

typedef struct {float x,y,z,rhw; DWORD colour; float u,v;} ZS_FontVertex;
static HRESULT paint_font_quad(IDirect3DDevice9 *device, const ZS_FontTile *tile, float x, float y, DWORD colour) {
    float right=x+tile->width, bottom=y+tile->height;
    float u=(float)tile->width/tile->texture_width, v=(float)tile->height/tile->texture_height;
    ZS_FontVertex quad[]={{x,y,0,1,colour,0,0},{right,y,0,1,colour,u,0},
                          {x,bottom,0,1,colour,0,v},{right,bottom,0,1,colour,u,v}};
    return IDirect3DDevice9_DrawPrimitiveUP(device, D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));
}

static int draw_font_label(IDirect3DDevice9 *device, const wchar_t *text, int count, int pixels,
                           int is_title, const RECT *area, int right, DWORD colour, int lines) {
    int limit = area->right - area->left;
    if (count <= 0 || count > 320 || pixels < 8 || pixels > 60 || limit < 4 || limit > 4096) return 0;
    if (font_device != device) {
        for (unsigned i=0;i<ZS_FONT_CACHE;i++) {
            if (font_tiles[i].texture) IDirect3DTexture9_Release(font_tiles[i].texture);
            font_tiles[i].texture=NULL;
        }
        font_device=device;
    }
    int weight=is_title ? FW_SEMIBOLD : FW_NORMAL;
    ZS_FontTile *tile=NULL, *oldest=&font_tiles[0];
    for (unsigned i=0;i<ZS_FONT_CACHE;i++) {
        ZS_FontTile *candidate=&font_tiles[i];
        if (candidate->texture && candidate->count==count && candidate->pixels==pixels &&
            candidate->weight==weight && candidate->limit==limit && candidate->lines==lines &&
            !memcmp(candidate->text,text,(size_t)count*sizeof(*text))) {tile=candidate;break;}
        if (!candidate->texture || (oldest->texture && candidate->used<oldest->used)) oldest=candidate;
    }
    if (!tile) {
        if (!make_font_tile(device,oldest,text,count,pixels,weight,limit,lines)) return 0;
        tile=oldest;
    }
    tile->used=++font_use;
    IDirect3DStateBlock9 *state=NULL;
    if (FAILED(IDirect3DDevice9_CreateStateBlock(device,D3DSBT_ALL,&state))) return 0;
    IDirect3DDevice9_SetVertexShader(device,NULL);
    IDirect3DDevice9_SetPixelShader(device,NULL);
    IDirect3DDevice9_SetFVF(device,D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ZENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ALPHATESTENABLE,FALSE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_ALPHABLENDENABLE,TRUE);
    IDirect3DDevice9_SetRenderState(device,D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
    IDirect3DDevice9_SetRenderState(device,D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    IDirect3DDevice9_SetRenderState(device,D3DRS_CULLMODE,D3DCULL_NONE);
    IDirect3DDevice9_SetTexture(device,0,(IDirect3DBaseTexture9 *)tile->texture);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_COLOROP,D3DTOP_MODULATE);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_ALPHAOP,D3DTOP_MODULATE);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
    IDirect3DDevice9_SetTextureStageState(device,0,D3DTSS_ALPHAARG2,D3DTA_DIFFUSE);
    IDirect3DDevice9_SetTextureStageState(device,1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    IDirect3DDevice9_SetSamplerState(device,0,D3DSAMP_MINFILTER,D3DTEXF_POINT);
    IDirect3DDevice9_SetSamplerState(device,0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
    float x=(float)(right ? area->right-tile->width : area->left)-0.5f, y=(float)area->top-0.5f;
    paint_font_quad(device,tile,x+1,y+1,0xD0141C22u);
    HRESULT draw=paint_font_quad(device,tile,x,y,colour);
    IDirect3DStateBlock9_Apply(state);
    IDirect3DStateBlock9_Release(state);
    return SUCCEEDED(draw);
}
#endif
