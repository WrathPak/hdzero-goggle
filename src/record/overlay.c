/* Pilot logo burned into the recording.
 *
 * The logo is a region attached to the encoder channel, so it is added after
 * the picture leaves the display path: it appears in the DVR file and the
 * pilot never sees it in the goggles. */
//#define LOG_NDEBUG 0
#define LOG_TAG "overlay"
#include <log/log.h>

#include <stdlib.h>
#include <string.h>

#include "mm_common.h"
#include "mm_comm_region.h"
#include "mpi_region.h"

#include "logo_file.h"
#include "overlay.h"

#define OVERLAY_HANDLE 7

static bool s_attached = false;
static MPP_CHN_S s_chn;

/* Fallback formats for encoders that only take 16-bit overlays. */
static uint16_t *overlay_to_16bit(const uint32_t *argb, size_t count, PIXEL_FORMAT_E fmt) {
    uint16_t *out = (uint16_t *)malloc(count * sizeof(uint16_t));
    if (out == NULL)
        return NULL;
    for (size_t i = 0; i < count; i++) {
        uint32_t const p = argb[i];
        uint32_t const a = p >> 24, r = (p >> 16) & 0xFF, g = (p >> 8) & 0xFF, b = p & 0xFF;
        if (fmt == MM_PIXEL_FORMAT_RGB_4444)
            out[i] = (uint16_t)(((a >> 4) << 12) | ((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4));
        else
            out[i] = (uint16_t)(((a >= 128) << 15) | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
    }
    return out;
}

static bool overlay_try(PIXEL_FORMAT_E fmt, const logo_header_t *hdr, const uint32_t *argb,
                        int x, int y) {
    RGN_ATTR_S attr;
    memset(&attr, 0, sizeof(attr));
    attr.enType = OVERLAY_RGN;
    attr.unAttr.stOverlay.mPixelFmt = fmt;
    attr.unAttr.stOverlay.mSize.Width = hdr->width;
    attr.unAttr.stOverlay.mSize.Height = hdr->height;

    if (AW_MPI_RGN_Create(OVERLAY_HANDLE, &attr) != SUCCESS) {
        LOGW("create fmt %d failed", fmt);
        return false;
    }

    size_t const count = (size_t)hdr->width * hdr->height;
    uint16_t *px16 = NULL;
    BITMAP_S bmp;
    memset(&bmp, 0, sizeof(bmp));
    bmp.mPixelFormat = fmt;
    bmp.mWidth = hdr->width;
    bmp.mHeight = hdr->height;
    if (fmt == MM_PIXEL_FORMAT_RGB_8888) {
        bmp.mpData = (void *)argb;
    } else {
        px16 = overlay_to_16bit(argb, count, fmt);
        bmp.mpData = px16;
    }

    bool ok = bmp.mpData != NULL && AW_MPI_RGN_SetBitMap(OVERLAY_HANDLE, &bmp) == SUCCESS;
    free(px16);

    if (ok) {
        RGN_CHN_ATTR_S chn_attr;
        memset(&chn_attr, 0, sizeof(chn_attr));
        chn_attr.bShow = TRUE;
        chn_attr.enType = OVERLAY_RGN;
        chn_attr.unChnAttr.stOverlayChn.stPoint.X = x;
        chn_attr.unChnAttr.stOverlayChn.stPoint.Y = y;
        chn_attr.unChnAttr.stOverlayChn.mFgAlpha = 128;
        chn_attr.unChnAttr.stOverlayChn.mBgAlpha = 0;
        chn_attr.unChnAttr.stOverlayChn.mLayer = 0;
        ok = AW_MPI_RGN_AttachToChn(OVERLAY_HANDLE, &s_chn, &chn_attr) == SUCCESS;
    }

    if (!ok) {
        LOGW("attach fmt %d failed", fmt);
        AW_MPI_RGN_Destroy(OVERLAY_HANDLE);
    }
    return ok;
}

void overlay_attach(VENC_CHN veChn, int frame_w, int frame_h) {
    overlay_detach();
    if (veChn < 0)
        return;

    logo_header_t hdr;
    uint32_t *argb = logo_file_read(LOGO_FILE, &hdr);
    if (argb == NULL)
        return;

    if (hdr.width + LOGO_ALIGN > (uint32_t)frame_w || hdr.height + LOGO_ALIGN > (uint32_t)frame_h) {
        LOGW("logo %ux%u does not fit %dx%d", hdr.width, hdr.height, frame_w, frame_h);
        free(argb);
        return;
    }

    int x, y;
    logo_position(frame_w, frame_h, hdr.width, hdr.height, hdr.corner, &x, &y);

    MPP_CHN_S const chn = {MOD_ID_VENC, 0, veChn};
    s_chn = chn;

    static const PIXEL_FORMAT_E formats[] = {
        MM_PIXEL_FORMAT_RGB_8888,
        MM_PIXEL_FORMAT_RGB_4444,
        MM_PIXEL_FORMAT_RGB_1555,
    };
    for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]) && !s_attached; i++) {
        s_attached = overlay_try(formats[i], &hdr, argb, x, y);
        if (s_attached)
            LOGI("logo %ux%u at %d,%d (fmt %d)", hdr.width, hdr.height, x, y, formats[i]);
    }
    free(argb);
}

void overlay_detach(void) {
    if (!s_attached)
        return;
    AW_MPI_RGN_DetachFromChn(OVERLAY_HANDLE, &s_chn);
    AW_MPI_RGN_Destroy(OVERLAY_HANDLE);
    s_attached = false;
}
