#ifndef RECORD_OVERLAY_H
#define RECORD_OVERLAY_H

#include "mm_comm_venc.h"

/* Lays the pilot logo (LOGO_FILE) over a recording encoder channel. Does
 * nothing when there is no logo, so it is safe to call on every start. */
void overlay_attach(VENC_CHN veChn, int frame_w, int frame_h);

/* Removes it again. Call before the encoder channel is destroyed. */
void overlay_detach(void);

#endif
