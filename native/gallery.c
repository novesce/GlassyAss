// SPDX-License-Identifier: GPL-3.0-only
#include "gallery.h"
#include "ios_spring.h"
#include "gnu23.h"
#include "ported.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>

static bool contains(const uint16_t *text, int start, int stop,
                     const uint16_t *query, int length, const int *prefix, bool folded) {
    if (stop-start < length) return false;
    for (int p=start, k=0; p<stop; ++p) {
        uint16_t c=text[p];
        if (!folded && c>='A' && c<='Z') c+='a'-'A';
        while (k && query[k]!=c) k=prefix[k-1];
        if (query[k]==c && ++k==length) return true;
    }
    return false;
}

int gallery_match(const uint16_t *text, int units, int *ends, int rows,
                  const uint16_t *query, int length, int base) {
    return gallery_search(text,units,ends,rows,query,length,base,true,ends);
}

int gallery_search(const uint16_t *text, int units, const int *ends, int rows,
                   const uint16_t *query, int length, int base, bool folded, int *matches) {
    return gallery_search_roots(text,units,ends,rows,query,length,base,folded,matches,nullptr);
}

static int fields(const int *ends,int rows,int units) {
    if (rows<0 || rows>INT32_MAX/2 || units<0 || (rows && !ends)) return -1;
    int last=0, longest=0;
    for (int i=0;i<port_gallery_name_fields(rows);i++) {
        if (i>=3 && (i&1) && ends[i]==-1) continue;
        if (ends[i]<last || ends[i]>units) return -1;
        longest=gnu_max(longest,ends[i]-last);
        last=ends[i];
    }
    return last==units ? longest : -1;
}

int gallery_root_fields(const uint16_t *text,int units,const int *ends,int rows,int *pairs) {
    if (rows>GALLERY_BLOCK || !pairs || (!text && units) || fields(ends,rows,units)<0) return -1;
    int count=0;
    for (int at=0;at<port_apps_name_field_count(rows);at++) {
        if (ends[at]<0) continue;
        int start=port_apps_first_name_field(at) ? 0 : ends[port_apps_previous_name_field(at)];
        if (start<0) start=ends[port_apps_previous_filename(at)];
        for (int j=start;j<ends[at];j++) if (text[j]>127) {
            pairs[2*count]=at;
            pairs[2*count+1]=start;
            ++count;
            break;
        }
    }
    return count;
}

int gallery_search_roots(const uint16_t *text,int units,const int *ends,int rows,
                         const uint16_t *query,int length,int base,bool folded,int *matches,
                         const struct gallery_roots *roots) {
    int longest=fields(ends,rows,units);
    if (longest<0 || (rows && !matches) || length<0 || base<0 || base>INT32_MAX-rows ||
        (!text && units) || (!query && length)) return -1;
    if (roots) {
        if (roots->count<0 || roots->count>2*rows || (roots->count && !roots->pairs) ||
            (roots->units && !roots->text)) return -1;
        int last=-1, end=0;
        for (int k=0;k<roots->count;k++) {
            int field=roots->pairs[2*k], stop=roots->pairs[2*k+1];
            if (field<=last || field>=2*rows || ends[field]<0 || stop<end || stop>roots->units) return -1;
            longest=gnu_max(longest,stop-end);
            last=field;
            end=stop;
        }
        if (end!=roots->units) return -1;
    } else if (!folded && length) {
        // ROOT may expand a single character beyond the longest original field.
        for (int i=0;i<units;++i) if (text[i]>127) return GALLERY_NEEDS_ROOT;
    }
    if (length > longest) return 0;
    if (!length) {
        for (int i = 0; i < rows; ++i) matches[i] = base+i;
        return rows;
    }

    // Build the prefix table once, even for repetitive names and long queries.
    int local[128];
    int *prefix = (size_t)length <= gnu_countof(local) ? local : calloc(length, sizeof(int));
    if (!prefix) return -1;
    prefix[0] = 0;
    for (int i = 1, k = 0; i < length; ++i) {
        while (k && query[k] != query[i]) k = prefix[k - 1];
        if (query[k] == query[i]) k++;
        prefix[i] = k;
    }
    int count=0, start=0, k=0, offset=0;
    bool folder=false, name=false;
    for (int i=0;i<rows;++i) {
        for (int at=port_gallery_filename_end(i);at<=port_gallery_folder_end(i);++at) {
            int stop=ends[at];
            if (stop<0) continue; // Reuse the last folder match.
            bool hit;
            if (roots && k<roots->count && roots->pairs[2*k]==at) {
                int end=roots->pairs[2*k+1];
                hit=contains(roots->text,offset,end,query,length,prefix,true);
                offset=end;
                ++k;
            } else hit=contains(text,start,stop,query,length,prefix,folded);
            if (at&1) folder=hit;
            else name=hit;
            start=stop;
        }
        if (folder || name) matches[count++]=base+i;
    }
    if (prefix != local) free(prefix);
    return count;
}

int gallery_append(int total,int rows,int count,int capacity,int cursor[SEARCH_FIELDS]) {
    int base=cursor[SEARCH_BASE], used=cursor[SEARCH_USED];
    if (base<0 || !port_gallery_search_more_rows(base,total) || rows<=0 || rows>total-base ||
        used<0 || used>base || used>capacity || count>rows) return -1;
    cursor[SEARCH_FOLD]=!port_gallery_fold_resolved(count);
    if (cursor[SEARCH_FOLD]) return capacity;
    if (port_gallery_search_failed(count)) return -1;
    cursor[SEARCH_BASE]=base+rows;
    cursor[SEARCH_USED]=port_gallery_result_length(used,count);
    return cursor[SEARCH_USED]>capacity ? port_gallery_result_capacity(total,used,count) : capacity;
}

void gallery_layout(float density, int sdk, int out[GALLERY_LAYOUT]) {
    // Round each product separately, as in Gallery.dp. The preview cap is
    // already in pixels and applies even on high-density displays.
    for (int dp=0; dp<GALLERY_NOTE_WIDTH; ++dp) out[dp]=port_dp(dp,density);
    out[GALLERY_NOTE_WIDTH]=port_dp(340,density);
    int tile=gnu_min(384,port_dp(128,density));
    out[port_gallery_request_edge(true)]=port_gallery_decode_size(true,tile);
    out[port_gallery_request_edge(false)]=port_gallery_decode_size(false,tile);
    out[GALLERY_PROVIDER_THUMBS]=port_gallery_thumbnail(true,sdk);
    out[GALLERY_IMAGE_DECODER]=port_gallery_image_decoder(sdk);
}

void gallery_screen(float density,int sdk,int out[GALLERY_SCREEN]) {
    gallery_layout(density,sdk,out);
    out[GALLERY_SELECTABLE]=port_gallery_selected_access(sdk);
    out[GALLERY_INSETS]=port_gallery_insets_controller(sdk);
    out[GALLERY_HIDDEN]=port_gallery_control_visibility(true);
    out[GALLERY_SHOWN]=port_gallery_control_visibility(false);
    out[GALLERY_IMMERSIVE]=port_gallery_system_flags(true);
    out[GALLERY_BARS]=port_gallery_system_flags(false);
}

void gallery_gui(float density,int sdk,int out[GALLERY_GUI]) {
    gallery_screen(density,sdk,out);
    static constexpr uint32_t glass=0x9828282c;
    static const struct { uint32_t color; int radius; } shapes[GS_COUNT]={
        [GS_GLASS]={glass,32}, [GS_ACTION]={0xff006be6,32}, [GS_CLEAR]={0,32},
        [GS_PAIR]={0xd627272a,32}, [GS_SEARCH]={glass,30}, [GS_ACTIVE]={0xff434347,26},
        [GS_INACTIVE]={0,26}, [GS_COVER]={0xff1c1c1e,15}, [GS_HEADING]={glass,28},
        [GS_THUMB]={0xff333336,5}
    };
    for (int i=0;i<GS_COUNT;++i) {
        int *p=out+GALLERY_SCREEN+i*GS_FIELDS;
        p[GS_FILL]=(int)shapes[i].color;
        p[GS_RADIUS]=out[shapes[i].radius];
        p[GS_STROKE]=shapes[i].color==glass ? 1 : 0;
        p[GS_EDGE]=p[GS_STROKE] ? 0x55ffffff : 0;
    }
    out[GS_BUTTON_SIZE]=out[48];
    out[GS_PAD]=out[14];
    out[GS_ACTION_PAD]=out[28];
    out[GS_PAD_Y]=out[6];
    out[GS_BUTTON_SP]=16;
    out[GS_ARROW_SP]=30;
    out[GS_RIPPLE]=0x407f8490;
    out[GS_INK]=0xffffffff;
    out[GS_ACTIVE_INK]=0xff69b5ff;
    out[GS_MUTED]=0xffaeaeb2;
    out[GS_SUBTITLE]=0xffeeeeef;
    out[GS_BAR_TOP]=0xcb000000;
    out[GS_BAR_MID]=0x91000000;
    out[GS_BAR_END]=0;
}

bool gallery_decode(int w, int h, int edge, bool legacy, int result[2]) {
    if (w <= 0 || h <= 0 || edge <= 0 || !result) return false;
    int side = gnu_max(w, h);
    if (legacy) {
        int sample = 1;
        while (side / sample > edge) sample *= 2;
        result[0] = sample;
        result[1] = 0;
    } else {
        float ratio = (float)edge / side;
        if (ratio >= 1) return false;
        result[0] = gnu_max(1, (int)roundf(w * ratio));
        result[1] = gnu_max(1, (int)roundf(h * ratio));
    }
    return true;
}

int gallery_event(float *s, int event, float a, float b, float value, int width, int height) {
    float factor = s[PHOTO_FACTOR], x = s[PHOTO_X], y = s[PHOTO_Y];
    float w = width, h = height;
    switch (event) {
    case PHOTO_RESET:
        s[PHOTO_FACTOR] = 1;
        s[PHOTO_X] = s[PHOTO_Y] = 0;
        break;
    case PHOTO_DOWN:
        s[PHOTO_SWIPE] = factor == 1;
        s[PHOTO_DOWN_X] = a;
        s[PHOTO_DOWN_Y] = b;
        break;
    case PHOTO_CANCEL:
        s[PHOTO_SWIPE] = 0;
        break;
    case PHOTO_UP: {
        bool swipe = s[PHOTO_SWIPE] != 0;
        s[PHOTO_SWIPE] = 0;
        float dx = a - s[PHOTO_DOWN_X];
        if (swipe && fabsf(dx) > fmaxf(value, fabsf(b - s[PHOTO_DOWN_Y])))
            return dx < 0 ? 1 : -1;
        break;
    }
    case PHOTO_PAN:
        if (factor > 1 && value == 1) {
            s[PHOTO_X] -= a;
            s[PHOTO_Y] -= b;
        }
        break;
    case PHOTO_SCALE: case PHOTO_TOGGLE: {
        if (!(factor >= 1 && factor <= 6)) break;
        float target = event == PHOTO_TOGGLE ? (factor > 1 ? 1 : 2) : gnu_clamp(factor * value, 1.f, 6.f);
        if (!isfinite(target)) break;
        float ratio = target / factor;
        s[PHOTO_X] = ratio * x + (1 - ratio) * (a - w / 2);
        s[PHOTO_Y] = ratio * y + (1 - ratio) * (b - h / 2);
        s[PHOTO_FACTOR] = target;
        break;
    }
    case PHOTO_DRAW: {
        if (!(a > 0 && b > 0)) break;
        float fit = fminf(w/a, h/b) * factor;
        float dw = fit * a, dh = fit * b;
        float limit_x = fmaxf(0, (dw - w)/2), limit_y = fmaxf(0, (dh - h)/2);
        s[PHOTO_X] = gnu_clamp(x, -limit_x, limit_x);
        s[PHOTO_Y] = gnu_clamp(y, -limit_y, limit_y);
        s[PHOTO_LEFT] = (w - dw)/2 + s[PHOTO_X];
        s[PHOTO_TOP] = (h - dh)/2 + s[PHOTO_Y];
        s[PHOTO_RIGHT] = s[PHOTO_LEFT] + dw;
        s[PHOTO_BOTTOM] = s[PHOTO_TOP] + dh;
        break;
    }
    }
    return 0;
}

int gallery_gesture(float *state,int event,float a,float b,float value,int w,int h,int index) {
    // The release decides dismissal, even if reduced motion skipped every
    // intermediate frame or the final move arrived with ACTION_UP.
    bool dismiss=event==PHOTO_UP && state[PHOTO_SWIPE] && h>0 &&
        b-state[PHOTO_DOWN_Y]>gnu_max(h*.18f,fabsf(a-state[PHOTO_DOWN_X]));
    int step=gallery_event(state,event,a,b,value,w,h);
    if (index<0) return step;
    if (dismiss) return PHOTO_DISMISS;
    if (port_gallery_transform_changed(event)) return PHOTO_DIRTY;
    return port_gallery_swipe_moved(step) ? port_gallery_swipe_target(index,step) : PHOTO_STILL;
}

int gallery_release(float *state,float x,float y,float threshold,int w,int h,
                    int index,int count,int axis,bool dragging,bool widget) {
    int target=gallery_gesture(state,PHOTO_UP,x,y,threshold,w,h,index);
    if (target==PHOTO_DISMISS && axis!=GM_HORIZONTAL && !widget) return PHOTO_DISMISS;
    if (axis!=GM_VERTICAL && target>=0 && target<count) return target;
    return dragging ? PHOTO_RETURN : PHOTO_STILL;
}

int gallery_page(int current, int request, bool loaded, bool empty_query) {
    if (!loaded || (request == GALLERY_BACK && current == GALLERY_LIBRARY)) return GALLERY_FINISH;
    if (request == GALLERY_BACK)
        return current == GALLERY_ALBUM ? GALLERY_COLLECTIONS : GALLERY_LIBRARY;
    if (request == GALLERY_SEARCH) return empty_query ? GALLERY_LIBRARY : GALLERY_RESULTS;
    return request;
}

int gallery_browse(int current,int request,bool loaded,bool empty,int first,int groups,
                   int out[BROWSE_FIELDS]) {
    if (!loaded && port_gallery_forward_request(request)) return GALLERY_IGNORE;
    int page=gallery_page(current,request,loaded,empty);
    if (port_gallery_finish_page(page)) return GALLERY_FINISH;
    if (port_gallery_reset_scroll(page,current)) first=0;
    bool collections=port_gallery_collections_tab(page);
    out[BROWSE_FIRST]=first;
    out[BROWSE_CLEAR]=port_gallery_clear_query(page);
    out[BROWSE_LIBRARY]=port_gallery_library_tab(collections);
    out[BROWSE_COLLECTIONS]=collections;
    out[BROWSE_SINGLE]=port_gallery_single_album(groups);
    out[BROWSE_SELECTION]=port_gallery_has_albums(groups) ? port_gallery_album_selection(first,groups) : -1;
    return page;
}

int gallery_reopen(const int64_t *ids, int rows, const int *subset, int count, int64_t id) {
    if (!ids || id == -1 || rows <= 0 || count < 0 || (!subset && count > rows)) return -1;
    for (int i=0; i<count; ++i) {
        int row = subset ? subset[i] : i;
        if ((unsigned)row < (unsigned)rows && ids[row] == id) return i;
    }
    return -1;
}

bool gallery_strip(int total, int width_dp, int current, int target, int out[STRIP_FIELDS]) {
    if (!out || target == current || port_gallery_before_first(target) || port_gallery_past_last(target,total)) return false;
    int n = port_gallery_show_strip(total) ? gnu_min(width_dp < 320 ? 3 : 5, total) : 0;
    out[STRIP_COUNT] = n;
    out[STRIP_START] = gnu_clamp(target - n/2, 0, total - n);
    out[STRIP_PREVIOUS] = port_gallery_previous_photo(target)>=0;
    out[STRIP_NEXT] = port_offset_1(target)<total;
    return true;
}

bool gallery_view(int total, int width_dp, int current, int target, bool widget,
                  struct gallery_view *view) {
    if (!view || !gallery_strip(total,width_dp,current,target,view->plan)) return false;
    int *p=view->plan, n=p[STRIP_COUNT], start=p[STRIP_START];
    int prior[STRIP_FIELDS];
    bool rebind=!gallery_strip(total,width_dp,-1,current,prior) || prior[STRIP_START]!=start;
    p[STRIP_BACK]=port_gallery_back_target(target);
    p[STRIP_FORWARD]=port_offset_1(target);
    p[STRIP_NAV]=port_gallery_view_navigation(total);
    p[STRIP_END]=STRIP_SLOTS;
    p[STRIP_DIRTY]=0;
    p[STRIP_SELECTED]=target-start;
    for (int i=0; i<n; ++i) {
        int position=start+i;
        bool selected=position==target;
        if (rebind || selected || position==current) p[STRIP_DIRTY]|=port_gallery_strip_bit(i);
        p[port_gallery_strip_position(i)]=position;
        view->alpha[i]=selected ? 1.f : .74f;
        view->scale[i]=selected ? 1.f : .83f;
        if (p[STRIP_DIRTY]&port_gallery_changed_slot_bit(i)) p[p[STRIP_END]++]=i;
    }
    for (int i=n;i<STRIP_MAX;i++) p[STRIP_POSITIONS+i]=-1;
    if (widget) snprintf(view->title,sizeof view->title,"Photos");
    else snprintf(view->title,sizeof view->title,"%d of %d",target+1,total);
    return true;
}

static float blend(float a, float b, float t) {
    return a + (b-a)*t;
}

// The photo always keeps its aspect ratio. Interpolate the visible crop,
// then cover it with the image, from a square cell to the full fit rectangle.
int gallery_motion(float p[static GM_LENGTH], int mode, float progress, int width, int height) {
    const float w = gnu_max(1,width), h = gnu_max(1,height);
    const float t = ios_spring_progress(progress);
    const float stride = w * 1.025f;
    float x = p[GM_DX], y = p[GM_DY], open = 1;
    int axis = 0;
    if (mode == GM_DRAG) {
        if (p[GM_STEP] == GM_VERTICAL || (!p[GM_STEP] && fabsf(y)>fabsf(x))) {
            axis = GM_VERTICAL;
            x *= .38f;
            if (y < 0) y *= .14f;
        } else {
            axis = GM_HORIZONTAL;
            y = 0;
            // During a drag BEGIN carries the available neighbors (back, forward).
            int neighbors=(int)p[GM_BEGIN];
            if (!(neighbors & (x>0 ? 1 : 2))) x *= .16f;
        }
    } else if (mode == GM_ZOOM) {
        x = y = 0;
    } else {
        if (mode == GM_OPEN || mode == GM_CLOSE)
            open = blend(p[GM_BEGIN],mode == GM_OPEN ? 1.f : 0.f,t);
        if (mode == GM_SLIDE) x += p[GM_STEP]*stride;
        x = blend(x,0,t);
        y = blend(y,0,t);
    }
    x = gnu_clamp(x,-stride,stride);
    p[GM_X] = x;
    p[GM_Y] = y;
    p[GM_OPENNESS] = open;
    p[GM_NEIGHBOR] = x + (x > 0 ? -stride : stride);
    const float pull = gnu_clamp(y/h,0.f,.75f);
    p[GM_DIM] = open * gnu_max(.04f,1.f-1.85f*pull);
    p[GM_CHROME] = gnu_clamp((open-.30f)*1.43f-5.f*pull,0.f,1.f);
    float *clip = p+GM_CLIP, *dst = p+GM_DRAW;
    const float *image=p+GM_IMAGE, *tile=p+GM_TILE;
    if (mode == GM_ZOOM) {
        for (int i=0;i<4;++i) dst[i]=clip[i]=blend(tile[i],image[i],t);
        return axis;
    }
    float iw = image[2]-image[0], ih = image[3]-image[1];
    if (iw<=0 || ih<=0) {
        __builtin_memset(clip,0,8*sizeof(float));
        return axis;
    }
    float shrink = 1.f - .60f*pull;
    float cx = (image[0]+image[2])*.5f, cy = (image[1]+image[3])*.5f;
    // Without a visible cell (e.g. a restored search result), settle in place.
    if (tile[2]<=tile[0] || tile[3]<=tile[1]) {
        tile = image;
        shrink *= .88f+.12f*open;
    }
    const float hx=iw*.5f*shrink, hy=ih*.5f*shrink;
    clip[0]=blend(tile[0],cx-hx,open)+x;
    clip[1]=blend(tile[1],cy-hy,open)+y;
    clip[2]=blend(tile[2],cx+hx,open)+x;
    clip[3]=blend(tile[3],cy+hy,open)+y;
    const float cover=gnu_max((clip[2]-clip[0])/iw,(clip[3]-clip[1])/ih);
    cx=(clip[2]+clip[0])*.5f;
    cy=(clip[3]+clip[1])*.5f;
    dst[0]=cx-iw*.5f*cover;
    dst[1]=cy-ih*.5f*cover;
    dst[2]=cx+iw*.5f*cover;
    dst[3]=cy+ih*.5f*cover;
    return axis;
}

static void place_neighbor(float *p) {
    const float dx=p[GM_NEIGHBOR];
    p[GM_SIDE]=p[GM_FIT]+dx;
    p[GM_SIDE+1]=p[GM_FIT+1];
    p[GM_SIDE+2]=p[GM_FIT+2]+dx;
    p[GM_SIDE+3]=p[GM_FIT+3];
}

void gallery_neighbor(float p[static GM_FRAME],int bw,int bh,int w,int h) {
    float s[PHOTO_STATE]={[PHOTO_FACTOR]=1};
    gallery_event(s,PHOTO_DRAW,bw,bh,0,w,h);
    for (int i=0;i<4;++i) p[GM_FIT+i]=s[PHOTO_LEFT+i];
    // During a drag the new thumbnail can arrive after this frame was planned.
    place_neighbor(p);
}

int gallery_render(float p[static GM_FRAME],int mode,float progress,int w,int h) {
    int axis=gallery_motion(p,mode,progress,w,h);
    p[GM_ALPHA]=gp_round(255.f*p[GM_DIM]);
    p[GM_FADE]=mode==GM_OPEN || mode==GM_CLOSE || mode==GM_DRAG || mode==GM_RETURN;
    place_neighbor(p);
    return axis;
}

static void notice(struct gallery_panel *out,const char *title,const char *detail,
                   const char *button,enum gallery_action action) {
    out->labels[GA_TITLE]=title;
    out->labels[GA_DETAIL]=detail;
    out->labels[GA_BUTTON]=button;
    out->values[GA_ACTION]=action;
}

void gallery_panel(enum gallery_stage stage,int count,int groups,bool opted,bool granted,
                   bool partial,bool retry,struct gallery_panel *out) {
    *out=(struct gallery_panel){};
    if (stage==GA_OPTIONS) {
        if (groups) {
            out->labels[0]="Zoom In";
            out->labels[1]="Zoom Out";
            out->values[0]=count>=-2 && count<=0 ? GA_ZOOM_IN : -GA_ZOOM_IN;
            out->values[1]=count>=0 && count<=2 ? GA_ZOOM_OUT : -GA_ZOOM_OUT;
        }
        out->labels[2]="Refresh";
        out->labels[3]="Manage Photo Access";
        out->values[2]=GA_REFRESH;
        out->values[3]=GA_ACCESS_MENU;
        return;
    }
    if (stage==GA_MANAGE) {
        out->labels[0]="Change selected photos";
        out->labels[1]="App settings";
        out->values[0]=GA_REQUEST;
        out->values[1]=GA_SETTINGS;
        return;
    }
    if (stage==GA_ACCESS) {
        bool allowed=granted || partial;
        out->labels[GA_SUBTITLE]="On this device";
        out->values[GA_VISIBLE]=opted && allowed;
        out->values[GA_FORGET]=opted && !allowed;
        if (!opted) notice(out,"Your photos stay here",
            "View photos on this device without uploading them or changing the originals.",
            allowed?"View photos":"Allow photo access",allowed?GA_OPT_VIEW:GA_OPT_REQUEST);
        else if (!allowed) notice(out,"Photo access is off",
            retry?"Allow GlassyAss to read photos so you can browse them here."
                 :"Open Permissions in the GlassyAss app settings to allow photo access.",
            retry?"Allow photo access":"Open settings",retry?GA_REQUEST:GA_SETTINGS);
        return;
    }
    if (stage==GA_LIBRARY && (count<0 || groups<0 || (count>0 && !groups))) {
        notice(out,"Can’t load photos","Check photo access and try again.","Try again",GA_REFRESH);
        return;
    }
    if (count<0) {
        notice(out,"Can’t load photos","Try again.","Search",GA_SEARCH);
        return;
    }
    snprintf(out->count,sizeof out->count,"%d photo%s%s",count,count==1?"":"s",partial?" · Selected only":"");
    out->labels[GA_SUBTITLE]=out->count;
    if (count) return;
    out->values[GA_FORGET]=stage==GA_LIBRARY;
    if (stage==GA_PHOTOS) notice(out,"No Results","Try another filename or album.","Search",GA_SEARCH);
    else if (partial) notice(out,"No photos selected","Choose which photos Gallery can show.",
                             "Select photos",GA_REQUEST);
    else notice(out,"No photos yet","Photos you take or save on this device will appear here.",
                "Refresh",GA_REFRESH);
}

int gallery_begin(float p[static GM_FRAME],int mode,int direction) {
    static constexpr int durations[]={335,280,235,235,250};
    static_assert(gnu_countof(durations)==GM_DRAG);
    if ((unsigned)mode>=GM_DRAG) return 0;
    p[GM_DX]=p[GM_X];
    p[GM_DY]=p[GM_Y];
    p[GM_BEGIN]=mode==GM_OPEN ? 0 : p[GM_OPENNESS];
    p[GM_STEP]=direction;
    return durations[mode];
}

int gallery_drag(float p[static GM_FRAME],float dx,float dy,int w,int h,int index,int count,int axis) {
    if (index<0 || index>=count) return GM_NO_SIDE;
    p[GM_DX]=dx;
    p[GM_DY]=dy;
    p[GM_BEGIN]=(index>0) | ((index+1<count)<<1);
    p[GM_STEP]=axis;
    if (gallery_render(p,GM_DRAG,0,w,h)!=GM_HORIZONTAL) return GM_NO_SIDE;
    return index+(p[GM_X]<0 ? 1 : -1);
}
