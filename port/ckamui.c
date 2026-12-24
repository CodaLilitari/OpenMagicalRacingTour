/* OpenMagicalRacingTour's port: Dreamcast VMU LCD, PVR texture slots, and CKamui renderer.
 *
 * Covers reached routines in 0x8C0ADEC0..0x8C0AFB20:
 *   - VMU LCD animation/polling helpers (0x8C0ADEC0..0x8C0AE140)
 *   - Kamui2 status strings & PVR texture manager (0x8C0AE240..0x8C0AECA0)
 *   - CKamui singleton class (0x8C0AECE0..0x8C0AFB20)
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b5_common.h"

/* ---- Shinobi / Kamui2 / engine external addresses -------------------------------------------- */

#define PD_LCD_WRITE            0x8C04614Cu
#define PD_LCD_CHECK_READY      0x8C0461B2u
#define PD_LCD_GET_DIRECTION    0x8C0461FCu
#define PD_LCD_IS_EXIST         0x8C0462B0u

#define KM_SET_SYSTEM_CONFIG    0x8C010620u
#define KM_SET_EOR_CALLBACK     0x8C010880u
#define KM_BEGIN_PASS           0x8C0108C0u
#define KM_BEGIN_SCENE          0x8C010A60u
#define KM_BLANK_SCREEN         0x8C010C80u
#define KM_CREATE_TEX_SURFACE   0x8C010EA0u
#define KM_END_PASS             0x8C010F60u
#define KM_END_SCENE            0x8C011100u
#define KM_FREE_TEXTURE         0x8C012D80u
#define KM_GEN_STRIP_HEAD_03    0x8C012DE0u
#define KM_LOAD_TEXTURE         0x8C014840u
#define KM_RENDER_TEXTURE       0x8C014A40u
#define KM_RENDER               0x8C014AC0u
#define KM_SET_BG_PLANE         0x8C014BC0u
#define KM_SET_BORDER_COLOR     0x8C016080u
#define KM_SET_CULLING_REG      0x8C0160C0u
#define KM_SET_DISPLAY_MODE     0x8C016120u
#define KM_SET_REGION_CLIP      0x8C016280u
#define KM_SET_PT_ALPHA_THRESH  0x8C0162C0u

#define FN_FATAL_PRINTF         0x8C05CFC0u
#define FN_DBG_SET_CURSOR       0x8C066660u
#define FN_DBG_CLEAR_RECT       0x8C0668C0u
#define FN_DBG_INIT_FONT        0x8C0669C0u
#define FN_DBG_PRINTF           0x8C066AA0u
#define FN_DBG_FLUSH            0x8C066D00u
#define FN_MEMPACK_PUSH         0x8C090B20u
#define FN_MEMPACK_POP          0x8C090BC0u
#define FN_FILE_LOAD_ALLOC      0x8C09F640u
#define FN_FILE_LOAD_TEMP       0x8C09F720u
#define FN_POLY_INIT            0x8C0C1D60u
#define FN_POLY_FLUSH           0x8C0C2560u
#define FN_DRAW_WIREFRAME_BAR   0x8C0C6820u
#define FN_DRAW_DEBUG_TEX       0x8C0C6860u

/* ---- Guest globals & read-only string addresses ---------------------------------------------- */

#define VMU_SLOT_0              0x8C13E7ECu
#define VMU_SLOT_1              0x8C13E7F4u
#define VMU_SLOT_2              0x8C13E7FCu
#define VMU_SLOT_3              0x8C13E804u
#define VMU_SLOT_TABLE          0x8C13E80Cu     /* uint32_t[4] pointers to slot structs */
#define VMU_ICON_TABLE          0x8C13E81Cu     /* uint32_t[] pointers to 48x32 bitmaps */
#define VMU_LAST_VBLANK_FRAME   0x8C13E858u
#define VMU_CUR_PORT_INDEX      0x8C13E85Cu
#define VMU_READY_SCRATCH       0x8C13E860u
#define VMU_SCROLL_BANNER       0x8C1437E0u
#define VBLANK_FRAME_COUNT      0x8C1238C0u

#define PVR_TEX_PTR_TABLE       0x8C14B700u     /* KMTexSurfaceDesc ** */
#define PVR_TEX_COUNT           0x8C14B704u     /* int32_t */
#define PVR_ANIM_TEX_POOL       0x8C14B708u     /* KMTexSurfaceDesc * (384 entries = 32*12) */
#define PVR_TEX_POOL            0x8C14B70Cu     /* KMTexSurfaceDesc * */
#define PVR_ANIM_GROUP_COUNT    0x8C14B710u     /* int32_t */

#define CKAMUI_SINGLETON        0x8C14B714u
#define CKAMUI_VTABLE           0x8C118EC8u
#define CKAMUI_TYPEINFO_NODE    0x8C1D0668u
#define CKAMUI_TYPEINFO_NAME    0x8C118ED8u     /* "6CKamui" */
#define CKAMUI_FLAG             0x8C176990u
#define CKAMUI_FONT_PVR_DATA    0x8C1769FCu
#define CKAMUI_DBG_CUR_X        0x8C176C0Cu
#define CKAMUI_DBG_CUR_Y        0x8C176C10u
#define CKAMUI_FONT_SURFACE     0x8C176C1Cu
#define CKAMUI_LAST_TEX_A       0x8C176C44u
#define CKAMUI_LAST_TEX_B       0x8C176C48u

#define GFX_DEBUG_FLAGS         0x8C123804u
#define GFX_WANT_DISPLAY_MODE   0x8C1238E8u
#define GFX_CUR_DISPLAY_MODE    0x8C1238F0u
#define GFX_CUR_BPP_MODE        0x8C1238F4u
#define GFX_PASS_MODE           0x8C1238FCu
#define GFX_FPS_VALUE           0x8C123900u
#define GFX_EXTRA_SURFACE       0x8C13BA64u

#define STR_KM_INV_DISP_MODE    0x8C118CD8u
#define STR_KM_INV_VID_MODE     0x8C118CF8u
#define STR_KM_NOT_ENOUGH_MEM   0x8C118D14u
#define STR_KM_INV_TEX_TYPE     0x8C118D30u
#define STR_KM_INV_MIPMAP_TEX   0x8C118D50u
#define STR_KM_CANT_FLIP        0x8C118D74u
#define STR_KM_INV_ADDR         0x8C118D90u
#define STR_KM_NO_HW            0x8C118DACu
#define STR_KM_INV_SETTING      0x8C118DCCu
#define STR_KM_INV_VTX_TYPE     0x8C118DE8u
#define STR_KM_NOT_IMPLEMENTED  0x8C118E08u
#define STR_KM_INV_PARAM        0x8C118E24u
#define STR_KM_UNDEFINED        0x8C118E40u
#define STR_PVR_ALLOC_FAIL      0x8C118E58u
#define STR_ILLEGAL_HEADER      0x8C118E84u
#define STR_FPS_DASH            0x8C118EB0u
#define STR_FPS_FMT             0x8C118EB8u
#define STR_MEM_FMT             0x8C118EC0u

#define MAGIC_SPVR              0x52565073u     /* "sPVR" */
#define MAGIC_PVRT              0x54525650u     /* "PVRT" */

/* ============================================================================================== */
/* VMU LCD Subsystem (0x8C0ADEC0 .. 0x8C0AE140)                                                   */
/* ============================================================================================== */

/* 0x8C0ADEC0: return VMU LCD slot struct pointer for controller port 0..3 */
uint32_t b5_vmu_get_slot(kr_ctx *c, uint32_t port_idx) {
    ENTER(0x8c0adec0u);
    if (port_idx == 3u) return VMU_SLOT_3;
    if (port_idx == 2u) return VMU_SLOT_2;
    if (port_idx == 1u) return VMU_SLOT_1;
    return VMU_SLOT_0;
}
PORT(8c0adec0) { c->r[0] = b5_vmu_get_slot(c, c->r[4]); }

/* 0x8C0ADF00: normalize VMU LCD slot animation state (scrolling -> 16, idle -> 11) */
uint32_t b5_vmu_get_state(kr_ctx *c, uint32_t slot) {
    ENTER(0x8c0adf00u);
    if (!slot) return 0u;
    uint32_t state = *VIEW(uint32_t, slot + 4u);
    if (state - 16u <= 968u) return 16u;
    if (state - 11u <= 3u) return 11u;
    return state;
}
PORT(8c0adf00) { c->r[0] = b5_vmu_get_state(c, c->r[4]); }

/* 0x8C0AE0E0: poll pdLcdCheckReady up to 99 times until LCD is ready or disconnected */
static void vmu_wait_ready(kr_ctx *c, uint32_t slot) {
    ENTER(0x8c0ae0e0u);
    FRAME(28);
    int32_t attempt = 1;
    for (;;) {
        uint32_t port = *VIEW(uint32_t, slot);
        uint32_t rc = b5_call2(c, PD_LCD_CHECK_READY, port, VMU_READY_SCRATCH);
        if (rc == 0u) *EDIT(uint32_t, slot + 4u) = 0u;
        if ((int32_t)rc != -1) break;
        attempt++;
        if (attempt > 99) break;
        SPEND(12);
    }
}
PORT(8c0ae0e0) { vmu_wait_ready(c, c->r[4]); }

/* 0x8C0AE140: compose and write the VMU 48x32 LCD bitmap if slot state changed */
static void vmu_write_lcd(kr_ctx *c, uint32_t slot, uint32_t prev_state) {
    ENTER(0x8c0ae140u);
    FRAME(1568);
    if (!slot) return;
    if (*VIEW(uint32_t, slot + 4u) == prev_state) return;
    if (!b5_call1(c, PD_LCD_GET_DIRECTION, *VIEW(uint32_t, slot))) return;

    uint32_t state = *VIEW(uint32_t, slot + 4u);
    if (state - 16u <= 968u) {
        uint32_t src_off = state - 16u;
        uint32_t dst_off = 0u;
        uint32_t buf_addr = IN_FRAME(0);
        for (int32_t row = 0; ; ) {
            uint8_t *dst = EDIT(uint8_t, buf_addr + dst_off);
            const uint8_t *src = VIEW(uint8_t, VMU_SCROLL_BANNER + src_off);
            for (int32_t col = 0; ; ) {
                dst[col] = src[col];
                col++;
                if (col == 48) break;
                SPEND(5);
            }
            src_off += 1017u;
            dst_off += 48u;
            row++;
            if (row > 31) break;
            SPEND(20);
        }
        uint32_t port = *VIEW(uint32_t, slot);
        uint32_t exists = b5_call1(c, PD_LCD_IS_EXIST, port);
        b5_call3(c, PD_LCD_WRITE, port, buf_addr, exists == 1u ? 3u : 0u);
    } else {
        uint32_t bitmap = *VIEW(uint32_t, VMU_ICON_TABLE + (state << 2));
        uint32_t port = *VIEW(uint32_t, slot);
        uint32_t exists = b5_call1(c, PD_LCD_IS_EXIST, port);
        b5_call3(c, PD_LCD_WRITE, port, bitmap, exists == 1u ? 3u : 0u);
    }
}
PORT(8c0ae140) { vmu_write_lcd(c, c->r[4], c->r[5]); }

/* 0x8C0AE0A0: set VMU LCD slot state and immediately push updated frame */
void b5_vmu_set_state(kr_ctx *c, uint32_t slot, uint32_t state) {
    ENTER(0x8c0ae0a0u);
    FRAME(8);
    if (!slot) return;
    uint32_t prev = *VIEW(uint32_t, slot + 4u);
    *EDIT(uint32_t, slot + 4u) = state;
    vmu_write_lcd(c, slot, prev);
}
PORT(8c0ae0a0) { b5_vmu_set_state(c, c->r[4], c->r[5]); }

/* 0x8C0AE040: step animated VMU LCD state (scroll banner or 4-frame idle loop) */
static void vmu_advance_anim(kr_ctx *c, uint32_t slot) {
    ENTER(0x8c0ae040u);
    FRAME(8);
    if (!slot) return;
    uint32_t prev = *VIEW(uint32_t, slot + 4u);
    if (prev - 16u <= 968u) {
        uint32_t next = (prev - 16u) + 19u;
        *EDIT(uint32_t, slot + 4u) = next;
        if (next > 984u) *EDIT(uint32_t, slot + 4u) = 16u;
    }
    uint32_t cur = *VIEW(uint32_t, slot + 4u);
    if (cur - 11u <= 3u) {
        uint32_t next = (cur - 11u) + 12u;
        *EDIT(uint32_t, slot + 4u) = next;
        if (next > 14u) *EDIT(uint32_t, slot + 4u) = 11u;
    }
    vmu_write_lcd(c, slot, prev);
}
PORT(8c0ae040) { vmu_advance_anim(c, c->r[4]); }

/* 0x8C0ADFE0: VBLANK-driven round-robin VMU LCD updater (1 port per tick) */
static void vmu_vblank_step(kr_ctx *c) {
    ENTER(0x8c0adfe0u);
    FRAME(12);
    uint32_t idx = *VIEW(uint32_t, VMU_CUR_PORT_INDEX);
    uint32_t slot = *VIEW(uint32_t, VMU_SLOT_TABLE + (idx << 2));
    vmu_advance_anim(c, slot);
    uint32_t next = *VIEW(uint32_t, VMU_CUR_PORT_INDEX) + 1u;
    *EDIT(uint32_t, VMU_CUR_PORT_INDEX) = (next == 4u) ? 0u : next;
    *EDIT(uint32_t, VMU_LAST_VBLANK_FRAME) = *VIEW(uint32_t, VBLANK_FRAME_COUNT);
}
PORT(8c0adfe0) { vmu_vblank_step(c); }

/* 0x8C0ADF40: check readiness across all 4 VMU LCD slots */
static void vmu_poll_all_ready(kr_ctx *c) {
    ENTER(0x8c0adf40u);
    FRAME(20);
    for (uint32_t i = 0u; i < 4u; i++) {
        if (i) SPEND(5);
        vmu_wait_ready(c, *VIEW(uint32_t, VMU_SLOT_TABLE + i * 4u));
    }
}
PORT(8c0adf40) { vmu_poll_all_ready(c); }

/* 0x8C0ADF80: ensure all 4 VMU LCD slots are running the scrolling banner */
static void vmu_start_all_scroll(kr_ctx *c) {
    ENTER(0x8c0adf80u);
    FRAME(24);
    for (uint32_t i = 0u; i < 4u; i++) {
        if (i) SPEND(12);
        uint32_t slot = *VIEW(uint32_t, VMU_SLOT_TABLE + i * 4u);
        if (b5_vmu_get_state(c, slot) != 16u) {
            b5_vmu_set_state(c, *VIEW(uint32_t, VMU_SLOT_TABLE + i * 4u), 16u);
        }
    }
}
PORT(8c0adf80) { vmu_start_all_scroll(c); }

/* ============================================================================================== */
/* Kamui2 Status & PVR Texture Manager (0x8C0AE240 .. 0x8C0AECA0)                                 */
/* ============================================================================================== */

/* 0x8C0AE240: map KMSTATUS code to guest diagnostic string address (0 on KMSTATUS_SUCCESS) */
static uint32_t kamui_status_string(kr_ctx *c, int32_t status) {
    ENTER(0x8c0ae240u);
    switch (status) {
    case 0:      return 0u;
    case 1:      return STR_KM_INV_DISP_MODE;
    case 2:      return STR_KM_INV_VID_MODE;
    case 3:      return STR_KM_NOT_ENOUGH_MEM;
    case 4:      return STR_KM_INV_TEX_TYPE;
    case 5:      return STR_KM_INV_MIPMAP_TEX;
    case 6:      return STR_KM_CANT_FLIP;
    case 7:      return STR_KM_INV_ADDR;
    case 8:      return STR_KM_NO_HW;
    case 9:      return STR_KM_INV_SETTING;
    case 10:     return STR_KM_INV_VTX_TYPE;
    case 120:    return STR_KM_NOT_IMPLEMENTED;
    case 0xDDDD: return STR_KM_INV_PARAM;
    default:     return STR_KM_UNDEFINED;
    }
}
PORT(8c0ae240) { c->r[0] = kamui_status_string(c, (int32_t)c->r[4]); }

/* 0x8C0AE500: free all allocated PVR textures and animated sub-texture pools */
static void pvr_free_all_textures(kr_ctx *c) {
    ENTER(0x8c0ae500u);
    FRAME(36);
    if (*VIEW(uint32_t, PVR_TEX_POOL) != 0u) {
        int32_t count = *VIEW(int32_t, PVR_TEX_COUNT);
        if (count > 0) {
            for (int32_t i = 0; ; ) {
                b5_call1(c, KM_FREE_TEXTURE, *VIEW(uint32_t, PVR_TEX_POOL) + (uint32_t)i * 40u);
                i++;
                if (i >= *VIEW(int32_t, PVR_TEX_COUNT)) break;
                SPEND(9);
            }
        }
    }
    if (*VIEW(uint32_t, PVR_TEX_POOL) != 0u) {
        int32_t groups = *VIEW(int32_t, PVR_ANIM_GROUP_COUNT);
        if (groups > 0) {
            int32_t total = groups * 12;
            if (total > 0) {
                for (int32_t i = 0; ; ) {
                    b5_call1(c, KM_FREE_TEXTURE, *VIEW(uint32_t, PVR_ANIM_TEX_POOL) + (uint32_t)i * 40u);
                    i++;
                    if (i >= total) break;
                    SPEND(9);
                }
            }
        }
    }
    *EDIT(uint32_t, PVR_TEX_COUNT) = 0u;
    uint32_t ptr_tbl = *VIEW(uint32_t, PVR_TEX_PTR_TABLE);
    if (ptr_tbl) {
        b5_syfree(c, ptr_tbl);
        *EDIT(uint32_t, PVR_TEX_PTR_TABLE) = 0u;
    }
    uint32_t pool = *VIEW(uint32_t, PVR_TEX_POOL);
    if (pool) {
        b5_syfree(c, pool);
        *EDIT(uint32_t, PVR_TEX_POOL) = 0u;
    }
    *EDIT(uint32_t, PVR_ANIM_TEX_POOL) = 0u;
    *EDIT(uint32_t, PVR_ANIM_GROUP_COUNT) = 0u;
}
PORT(8c0ae500) { pvr_free_all_textures(c); }

/* 0x8C0AE5E0: allocate PVR texture descriptor pool (count + 384 animated slots) */
static void pvr_alloc_texture_slots(kr_ctx *c, int32_t count) {
    ENTER(0x8c0ae5e0u);
    FRAME(28);
    *EDIT(int32_t, PVR_TEX_COUNT) = count;
    uint32_t pool = b5_symalloc(c, (uint32_t)((count + 384) * 40));
    *EDIT(uint32_t, PVR_TEX_POOL) = pool;
    uint32_t ptrs = b5_symalloc(c, (uint32_t)count << 2);
    *EDIT(uint32_t, PVR_TEX_PTR_TABLE) = ptrs;
    if (*VIEW(uint32_t, PVR_TEX_POOL) == 0u || ptrs == 0u) {
        ON_STACK(8) {
            *EDIT(uint32_t, IN_FRAME(0)) = STR_PVR_ALLOC_FAIL;
            *EDIT(int32_t, IN_FRAME(4)) = count;
            b5_call0(c, FN_FATAL_PRINTF);
        }
    }
    uint32_t base = *VIEW(uint32_t, PVR_TEX_POOL);
    *EDIT(uint32_t, PVR_ANIM_TEX_POOL) = base + (uint32_t)(count * 40);
    *EDIT(uint32_t, PVR_ANIM_GROUP_COUNT) = 0u;
    if (count > 0) {
        uint32_t tbl = *VIEW(uint32_t, PVR_TEX_PTR_TABLE);
        uint32_t cur = base;
        for (int32_t i = 0; ; ) {
            *EDIT(uint32_t, tbl) = cur;
            tbl += 4u;
            cur += 40u;
            i++;
            if (i >= count) break;
            SPEND(6);
        }
    }
}
PORT(8c0ae5e0) { pvr_alloc_texture_slots(c, (int32_t)c->r[4]); }

/* 0x8C0AE6A0: parse sPVR/PVRT stream at *stream_ptr into a 40-byte surface descriptor */
static uint32_t pvr_load_texture_mem(kr_ctx *c, uint32_t stream_ptr_addr, uint32_t desc) {
    ENTER(0x8c0ae6a0u);
    FRAME(44);
    uint32_t cur = *VIEW(uint32_t, stream_ptr_addr);
    b5_memset(c, desc, 0u, 40u);

    uint32_t spvr = 0u;
    if (*VIEW(uint32_t, cur) == MAGIC_SPVR) {
        spvr = cur;
        cur += 8u;
        *EDIT(uint32_t, stream_ptr_addr) = cur;
        int16_t raw_w = *VIEW(int16_t, spvr + 4u);
        *EDIT(int16_t, desc + 0x20u) = (int16_t)(raw_w & 0x1FFF);
        *EDIT(int16_t, desc + 0x22u) = *VIEW(int16_t, spvr + 6u);
        if (raw_w < 0) *EDIT(uint8_t, desc + 0x26u) |= 1u;
        if (*VIEW(uint16_t, spvr + 4u) & 0x4000u) *EDIT(uint8_t, desc + 0x26u) |= 2u;
        if (*VIEW(uint16_t, spvr + 4u) & 0x2000u) *EDIT(uint8_t, desc + 0x26u) |= 4u;
    }

    *EDIT(int8_t, desc + 0x27u) = -1;
    uint32_t magic = *VIEW(uint32_t, cur);
    if (magic != MAGIC_PVRT) return STR_ILLEGAL_HEADER;

    uint32_t pvrt = cur;
    uint32_t pixels = cur + 16u;
    if (!spvr) {
        *EDIT(int16_t, desc + 0x20u) = *VIEW(int16_t, pvrt + 0x0Cu);
        *EDIT(int16_t, desc + 0x22u) = *VIEW(int16_t, pvrt + 0x0Eu);
    }

    uint32_t w = *VIEW(uint16_t, pvrt + 0x0Cu);
    uint32_t h = *VIEW(uint16_t, pvrt + 0x0Eu);
    uint32_t fmt = *VIEW(uint32_t, pvrt + 0x08u);
    int32_t create_rc = (int32_t)b5_call4(c, KM_CREATE_TEX_SURFACE, desc, w, h, fmt);
    uint32_t err = kamui_status_string(c, create_rc);
    if (err) return err;

    int32_t load_rc = (int32_t)b5_call2(c, KM_LOAD_TEXTURE, desc, pixels);
    *EDIT(uint32_t, stream_ptr_addr) = *VIEW(uint32_t, stream_ptr_addr) + *VIEW(uint32_t, pvrt + 4u) + 8u;

    if (*VIEW(uint8_t, desc + 0x26u) & 4u) {
        if (*VIEW(int32_t, PVR_ANIM_GROUP_COUNT) <= 31) {
            *EDIT(uint8_t, desc + 0x27u) = (uint8_t)*VIEW(uint32_t, PVR_ANIM_GROUP_COUNT);
            for (int32_t frame = 0; ; ) {
                int32_t group = *VIEW(int32_t, PVR_ANIM_GROUP_COUNT);
                uint32_t sub_desc = *VIEW(uint32_t, PVR_ANIM_TEX_POOL) + (uint32_t)((group * 12 + frame) * 40);
                uint32_t sub_err = pvr_load_texture_mem(c, stream_ptr_addr, sub_desc);
                if (sub_err) return sub_err;
                frame++;
                if (frame > 11) break;
                SPEND(20);
            }
            *EDIT(int32_t, PVR_ANIM_GROUP_COUNT) = *VIEW(int32_t, PVR_ANIM_GROUP_COUNT) + 1;
        } else {
            for (int32_t skip = 1; ; ) {
                uint32_t next = *VIEW(uint32_t, stream_ptr_addr);
                if (*VIEW(uint32_t, next) != magic) {
                    SPEND(122);
                    return STR_ILLEGAL_HEADER;
                }
                *EDIT(uint32_t, stream_ptr_addr) = next + *VIEW(uint32_t, next + 4u) + 8u;
                skip++;
                if (skip > 12) break;
                SPEND(11);
            }
        }
    }
    return kamui_status_string(c, load_rc);
}
PORT(8c0ae6a0) { c->r[0] = pvr_load_texture_mem(c, c->r[4], c->r[5]); }

/* 0x8C0AE8A0: load a PVR texture from temporary MEMPACK buffer */
static uint32_t pvr_load_texture_stream(kr_ctx *c, uint32_t path, uint32_t desc) {
    ENTER(0x8c0ae8a0u);
    FRAME(20);
    b5_memset(c, desc, 0u, 40u);
    b5_call0(c, FN_MEMPACK_PUSH);
    uint32_t buf = b5_call1(c, FN_FILE_LOAD_TEMP, path);
    if (!buf) {
        b5_call0(c, FN_MEMPACK_POP);
        return 0u;
    }
    *EDIT(uint32_t, IN_FRAME(0)) = buf;
    uint32_t err = pvr_load_texture_mem(c, IN_FRAME(0), desc);
    uint32_t ok = (err == 0u) ? 1u : 0u;
    b5_call0(c, FN_MEMPACK_POP);
    return ok;
}
PORT(8c0ae8a0) { c->r[0] = pvr_load_texture_stream(c, c->r[4], c->r[5]); }

/* 0x8C0AE940: free a single Kamui2 texture surface */
static void pvr_free_texture(kr_ctx *c, uint32_t desc) {
    ENTER(0x8c0ae940u);
    FRAME(8);
    b5_call1(c, KM_FREE_TEXTURE, desc);
}
PORT(8c0ae940) { pvr_free_texture(c, c->r[4]); }

/* 0x8C0AE960: load a standalone .PVR file via syMalloc, scan for PVRT header, and upload */
static uint32_t pvr_load_texture_file(kr_ctx *c, uint32_t path, uint32_t desc) {
    ENTER(0x8c0ae960u);
    FRAME(32);
    uint32_t buf = b5_call2(c, FN_FILE_LOAD_ALLOC, path, IN_FRAME(0));
    if (!buf) return 0u;

    int32_t size = *VIEW(int32_t, IN_FRAME(0));
    int32_t off = 0;
    uint32_t cur = buf;
    if (off < size) {
        for (;;) {
            if (*VIEW(uint32_t, cur) == MAGIC_PVRT) break;
            off += 4;
            cur += 4u;
            if (off >= size) break;
            SPEND(7);
        }
    }
    if (off >= size) {
        b5_syfree(c, buf);
        return 0u;
    }
    uint32_t w = *VIEW(uint16_t, cur + 0x0Cu);
    uint32_t h = *VIEW(uint16_t, cur + 0x0Eu);
    uint32_t fmt = *VIEW(uint32_t, cur + 0x08u);
    uint32_t rc = b5_call4(c, KM_CREATE_TEX_SURFACE, desc, w, h, fmt);
    cur += 16u;
    if (rc != 0u) {
        b5_syfree(c, buf);
        return 0u;
    }
    rc = b5_call2(c, KM_LOAD_TEXTURE, desc, cur);
    b5_syfree(c, buf);
    return rc == 0u ? 1u : 0u;
}
PORT(8c0ae960) { c->r[0] = pvr_load_texture_file(c, c->r[4], c->r[5]); }

/* 0x8C0AEC60: query cached width/height of a texture slot (defaulting to 32x32 out of range) */
static void pvr_get_texture_size(kr_ctx *c, uint32_t tex_id, uint32_t out_w, uint32_t out_h) {
    ENTER(0x8c0aec60u);
    int32_t idx = (int32_t)(tex_id & 0x3FFFu);
    if (idx > *VIEW(int32_t, PVR_TEX_COUNT)) {
        *EDIT(int32_t, out_h) = 32;
        *EDIT(int32_t, out_w) = 32;
        return;
    }
    uint32_t desc = *VIEW(uint32_t, *VIEW(uint32_t, PVR_TEX_PTR_TABLE) + ((uint32_t)idx << 2));
    *EDIT(int32_t, out_w) = *VIEW(int16_t, desc + 0x20u);
    *EDIT(int32_t, out_h) = *VIEW(int16_t, desc + 0x22u);
}
PORT(8c0aec60) { pvr_get_texture_size(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0AECA0: return whether texture slot has the alpha/translucent flag (bit 1 of +0x26) */
static uint32_t pvr_texture_has_alpha(kr_ctx *c, uint32_t tex_id) {
    ENTER(0x8c0aeca0u);
    int32_t idx = (int32_t)(tex_id & 0x3FFFu);
    if (idx > *VIEW(int32_t, PVR_TEX_COUNT)) return 0u;
    uint32_t desc = *VIEW(uint32_t, *VIEW(uint32_t, PVR_TEX_PTR_TABLE) + ((uint32_t)idx << 2));
    return (uint32_t)(((int32_t)*VIEW(int8_t, desc + 0x26u) >> 1) & 1);
}
PORT(8c0aeca0) { c->r[0] = pvr_texture_has_alpha(c, c->r[4]); }

/* ============================================================================================== */
/* CKamui Singleton Renderer (0x8C0AECE0 .. 0x8C0AFB20)                                           */
/* ============================================================================================== */

/* 0x8C0AECE0 */
static uint32_t ckamui_get_flag(kr_ctx *c) {
    ENTER(0x8c0aece0u);
    return *VIEW(uint32_t, CKAMUI_FLAG);
}
PORT(8c0aece0) { c->r[0] = ckamui_get_flag(c); }

/* 0x8C0AED00 */
static void ckamui_set_flag(kr_ctx *c, uint32_t flag) {
    ENTER(0x8c0aed00u);
    *EDIT(uint32_t, CKAMUI_FLAG) = flag ? 1u : 0u;
}
PORT(8c0aed00) { ckamui_set_flag(c, c->r[4]); }

/* 0x8C0AED20: CKamui::CKamui() */
static void ckamui_ctor(kr_ctx *c, uint32_t self) {
    ENTER(0x8c0aed20u);
    FRAME(20);
    *EDIT(uint32_t, self + 0x2B2E4u) = CKAMUI_VTABLE;
    b5_memset(c, self + 0x0Cu, 0u, 504u);
    b5_memset(c, self + 0x20Cu, 0u, 32u);
    b5_memset(c, self + 0x22Cu, 0u, 32u);
    b5_memset(c, self + 0x25Cu, 0u, 32u);
    *EDIT(uint32_t, self + 0x258u) = 0u;
    *EDIT(uint32_t, self + 0x00u) = 0u;
    *EDIT(uint32_t, self + 0x2B2A0u) = 0u;
    *EDIT(uint8_t, self + 0x2B280u) = 0u;
    *EDIT(uint32_t, self + 0x2B2A4u) = 0u;
    *EDIT(uint32_t, self + 0x2B2A8u) = 1u;
    *EDIT(uint32_t, self + 0x2B27Cu) = 0u;
    *EDIT(int32_t, CKAMUI_LAST_TEX_A) = -1;
    *EDIT(int32_t, CKAMUI_LAST_TEX_B) = -1;
    *EDIT(uint32_t, self + 0x2B2DCu) = 0u;
    *EDIT(uint32_t, self + 0x2B2E0u) = 0u;
}
PORT(8c0aed20) { ckamui_ctor(c, c->r[4]); }

/* 0x8C0AEE40: CKamui::Shutdown() */
static void ckamui_shutdown(kr_ctx *c, uint32_t self) {
    ENTER(0x8c0aee40u);
    FRAME(12);
    if (*VIEW(uint32_t, self) == 1u) {
        uint32_t vbuf = *VIEW(uint32_t, self + 0x258u);
        if (vbuf) b5_syfree(c, vbuf);
        *EDIT(uint32_t, self) = 2u;
    }
}
PORT(8c0aee40) { ckamui_shutdown(c, c->r[4]); }

/* 0x8C0AEDE0: CKamui::~CKamui(deleting_flags) */
static void ckamui_dtor(kr_ctx *c, uint32_t self, uint32_t flags) {
    ENTER(0x8c0aede0u);
    FRAME(16);
    *EDIT(uint32_t, self + 0x2B2E4u) = CKAMUI_VTABLE;
    ckamui_shutdown(c, self);
    if (flags & 1u) b5_call1(c, B5_OP_DELETE, self);
}
PORT(8c0aede0) { ckamui_dtor(c, c->r[4], c->r[5]); }

/* 0x8C0AEEE0: create render-to-texture surface (1024x512) and upload debug font PVR */
static void ckamui_init_rt_and_font(kr_ctx *c, uint32_t self) {
    ENTER(0x8c0aeee0u);
    FRAME(20);
    uint32_t rt_desc = self + 0x2B2ACu;
    b5_memset(c, rt_desc, 0u, 40u);
    *EDIT(int16_t, self + 0x2B2CCu) = 1024;
    *EDIT(int16_t, self + 0x2B2CEu) = 512;
    uint32_t rc = b5_call4(c, KM_CREATE_TEX_SURFACE, rt_desc, 1024u, 512u, 2305u);
    *EDIT(uint32_t, self + 0x2B2D4u) = (rc == 0u) ? 1u : 0u;
    *EDIT(uint32_t, IN_FRAME(0)) = CKAMUI_FONT_PVR_DATA;
    pvr_load_texture_mem(c, IN_FRAME(0), CKAMUI_FONT_SURFACE);
    b5_call0(c, FN_DBG_INIT_FONT);
}
PORT(8c0aeee0) { ckamui_init_rt_and_font(c, c->r[4]); }

/* 0x8C0AEF80: free level textures and switch Kamui2 pass/autosort configuration */
static void ckamui_reset_mode(kr_ctx *c, uint32_t self, uint32_t autosort_mode) {
    ENTER(0x8c0aef80u);
    FRAME(20);
    uint32_t flags = autosort_mode ? 0x00100010u : 32u;
    pvr_free_all_textures(c);
    if (*VIEW(uint32_t, self + 0x10u) != flags) {
        *EDIT(uint32_t, self + 0x10u) = flags;
        b5_call1(c, KM_SET_SYSTEM_CONFIG, self + 0x0Cu);
        b5_call1(c, KM_BLANK_SCREEN, 1u);
    }
    ckamui_init_rt_and_font(c, self);
    *EDIT(uint32_t, GFX_PASS_MODE) = autosort_mode ? 2u : 3u;
    b5_memset(c, GFX_EXTRA_SURFACE, 0u, 40u);
}
PORT(8c0aef80) { ckamui_reset_mode(c, c->r[4], c->r[5]); }

/* 0x8C0AF800: configure Kamui2 background plane strip and full-screen gradient triangle */
static void ckamui_set_background_plane(kr_ctx *c, uint32_t self, uint32_t top_color, uint32_t bottom_color) {
    ENTER(0x8c0af800u);
    FRAME(332);
    *EDIT(uint32_t, self + 4u) = top_color;
    *EDIT(uint32_t, self + 8u) = bottom_color;

    uint32_t strip_head = IN_FRAME(0);      /* 64 bytes */
    uint32_t strip_ctx = IN_FRAME(64);      /* 144 bytes */
    uint32_t verts = IN_FRAME(208);         /* 96 bytes (3 x 32) */

    b5_memset(c, strip_ctx, 0u, 144u);
    b5_memset(c, strip_head, 0u, 64u);

    *EDIT(uint32_t, strip_ctx + 0x00u) = 144u;
    *EDIT(uint32_t, strip_ctx + 0x04u) = 0u;
    *EDIT(uint32_t, strip_ctx + 0x08u) = 0u;
    *EDIT(uint32_t, strip_ctx + 0x18u) = 1u;
    *EDIT(uint32_t, strip_ctx + 0x0Cu) = 0u;
    *EDIT(uint32_t, strip_ctx + 0x1Cu) = 4u;
    *EDIT(uint32_t, strip_ctx + 0x20u) = 0u;
    *EDIT(uint32_t, strip_ctx + 0x24u) = 0u;
    *EDIT(uint32_t, strip_ctx + 0x50u) = 10u;
    *EDIT(uint32_t, strip_ctx + 0x58u) = 0u;
    *EDIT(uint32_t, strip_ctx + 0x5Cu) = 0u;
    *EDIT(uint32_t, strip_ctx + 0x64u) = 0u;
    *EDIT(uint32_t, strip_ctx + 0x54u) = 11u;
    *EDIT(uint32_t, strip_ctx + 0x68u) = 0u;
    *EDIT(uint32_t, strip_ctx + 0x60u) = 2u;

    b5_call2(c, KM_GEN_STRIP_HEAD_03, strip_head, strip_ctx);
    b5_memset(c, verts, 0u, 96u);

    /* Vertex 0: (0.0, 479.0), bottom_color */
    *EDIT(float, verts + 0x04u) = 0.0f;
    *EDIT(float, verts + 0x08u) = 479.0f;
    *EDIT(uint32_t, verts + 0x0Cu) = 0x322BCC77u;
    *EDIT(uint32_t, verts + 0x18u) = bottom_color;

    /* Vertex 1: (319.0, 0.0), top_color */
    *EDIT(float, verts + 0x24u) = 319.0f;
    *EDIT(float, verts + 0x28u) = 0.0f;
    *EDIT(uint32_t, verts + 0x2Cu) = 0x322BCC77u;
    *EDIT(uint32_t, verts + 0x38u) = top_color;

    /* Vertex 2: (639.0, 479.0), bottom_color */
    *EDIT(float, verts + 0x44u) = 639.0f;
    *EDIT(float, verts + 0x48u) = 479.0f;
    *EDIT(uint32_t, verts + 0x4Cu) = 0x322BCC77u;
    *EDIT(uint32_t, verts + 0x58u) = bottom_color;

    ON_STACK(4) {
        *EDIT(uint32_t, IN_FRAME(0)) = verts + 0x40u;
        b5_call4(c, KM_SET_BG_PLANE, strip_head, 0u, verts, verts + 0x20u);
    }
}
PORT(8c0af800) { ckamui_set_background_plane(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0AF020: CKamui::Init(autosort_mode) */
static void ckamui_init(kr_ctx *c, uint32_t self, uint32_t autosort_mode) {
    ENTER(0x8c0af020u);
    FRAME(20);
    b5_call1(c, KM_SET_EOR_CALLBACK, self + 588u);
    *EDIT(uint32_t, self + 0x204u) = self + 524u;
    *EDIT(uint32_t, self + 0x208u) = self + 556u;

    uint32_t raw_vbuf = b5_symalloc(c, 0x200000u);
    uint32_t p2_vbuf = (raw_vbuf & 0x0FFFFFFFu) | 0xA0000000u;
    *EDIT(uint32_t, self + 0x258u) = p2_vbuf;
    *EDIT(uint32_t, self + 0x0Cu) = 504u;

    if (autosort_mode) {
        *EDIT(uint32_t, self + 0x10u) = 0x00100010u;
        *EDIT(uint32_t, GFX_PASS_MODE) = 2u;
    } else {
        *EDIT(uint32_t, self + 0x10u) = 32u;
        *EDIT(uint32_t, GFX_PASS_MODE) = 3u;
    }
    if (*VIEW(uint32_t, self) == 0u) {
        *EDIT(uint32_t, self + 0x10u) |= 1u;
    }

    *EDIT(uint32_t, self + 0x14u) = self + 516u;
    *EDIT(uint32_t, self + 0x20u) = 0x380000u;
    *EDIT(uint32_t, self + 0x24u) = 0x1000u;
    *EDIT(uint32_t, self + 0x28u) = 1024u;
    *EDIT(uint32_t, self + 0x2Cu) = self + 636u;
    *EDIT(uint32_t, self + 0x30u) = self + 604u;
    *EDIT(uint32_t, self + 0x18u) = 2u;
    *EDIT(uint32_t, self + 0x34u) = 2u;
    *EDIT(uint32_t, self + 0x38u) = *VIEW(uint32_t, self + 0x258u);
    *EDIT(uint32_t, self + 0x3Cu) = 0x200000u;
    *EDIT(uint32_t, self + 0x40u) = 1u;
    *EDIT(uint32_t, self + 0x44u) = 0u;
    *EDIT(float, self + 0x54u) = 55.0f;
    *EDIT(float, self + 0x58u) = 0.0f;
    *EDIT(float, self + 0x5Cu) = 25.0f;
    *EDIT(float, self + 0x60u) = 0.0f;
    *EDIT(float, self + 0x64u) = 20.0f;

    b5_call1(c, KM_SET_SYSTEM_CONFIG, self + 0x0Cu);
    *EDIT(uint32_t, self) = 1u;
    kr_setf(c, 4, 1.0f);
    b5_call0(c, KM_SET_CULLING_REG);
    ckamui_set_background_plane(c, self, 0u, 0u);
    ON_STACK(4) {
        *EDIT(uint32_t, IN_FRAME(0)) = 0u;
        b5_call0(c, KM_SET_BORDER_COLOR);
    }
    *EDIT(uint32_t, self + 0x2B27Cu) = 0u;
    b5_call0(c, FN_POLY_INIT);
    ckamui_init_rt_and_font(c, self);
    b5_call1(c, KM_SET_PT_ALPHA_THRESH, 255u);
}
PORT(8c0af020) { ckamui_init(c, c->r[4], c->r[5]); }

/* 0x8C0AF1C0: CKamui::BeginFrame() */
static void ckamui_begin_frame(kr_ctx *c, uint32_t self) {
    ENTER(0x8c0af1c0u);
    FRAME(16);
    uint32_t want_mode = *VIEW(uint32_t, GFX_WANT_DISPLAY_MODE);
    if (*VIEW(uint32_t, GFX_CUR_DISPLAY_MODE) != want_mode) {
        *EDIT(uint32_t, GFX_CUR_DISPLAY_MODE) = want_mode;
        b5_call1(c, KM_BLANK_SCREEN, 1u);
        b5_call4(c, KM_SET_DISPLAY_MODE,
                 *VIEW(uint32_t, GFX_CUR_DISPLAY_MODE),
                 *VIEW(uint32_t, GFX_CUR_BPP_MODE), 1u, 0u);
    }
    b5_call4(c, KM_SET_REGION_CLIP, 0u, 0u, 640u, 480u);
    b5_call1(c, KM_BEGIN_SCENE, self + 12u);
    b5_call1(c, KM_BEGIN_PASS, self + 604u);
}
PORT(8c0af1c0) { ckamui_begin_frame(c, c->r[4]); }

/* 0x8C0AF260: draw optional FPS and syMallocStat debug text overlays */
static void ckamui_draw_debug_overlay(kr_ctx *c, uint32_t self, uint32_t present_now) {
    ENTER(0x8c0af260u);
    FRAME(36);
    if (*VIEW(uint32_t, GFX_DEBUG_FLAGS) & 1u) {
        if (present_now) {
            b5_call2(c, FN_DBG_SET_CURSOR,
                     *VIEW(uint32_t, CKAMUI_DBG_CUR_X),
                     *VIEW(uint32_t, CKAMUI_DBG_CUR_Y));
            int32_t fps = *VIEW(int32_t, GFX_FPS_VALUE);
            if (fps > 99) {
                ON_STACK(4) {
                    *EDIT(uint32_t, IN_FRAME(0)) = STR_FPS_DASH;
                    b5_call0(c, FN_DBG_PRINTF);
                }
            } else {
                ON_STACK(8) {
                    *EDIT(uint32_t, IN_FRAME(0)) = STR_FPS_FMT;
                    *EDIT(int32_t, IN_FRAME(4)) = fps;
                    b5_call0(c, FN_DBG_PRINTF);
                }
            }
        }
        *EDIT(uint32_t, self + 0x2B2DCu) = 1u;
    } else if (*VIEW(uint32_t, self + 0x2B2DCu) != 0u) {
        b5_call4(c, FN_DBG_CLEAR_RECT,
                 *VIEW(uint32_t, CKAMUI_DBG_CUR_X),
                 *VIEW(uint32_t, CKAMUI_DBG_CUR_Y), 10u, 1u);
        *EDIT(uint32_t, self + 0x2B2DCu) = 0u;
    }

    if (*VIEW(uint32_t, GFX_DEBUG_FLAGS) & 32u) {
        if (present_now) {
            uint32_t free_addr = IN_FRAME(0);
            uint32_t max_addr = IN_FRAME(4);
            b5_call2(c, B5_SY_MALLOC_STAT, free_addr, max_addr);
            b5_call2(c, FN_DBG_SET_CURSOR,
                     *VIEW(uint32_t, CKAMUI_DBG_CUR_X) - 10u,
                     *VIEW(uint32_t, CKAMUI_DBG_CUR_Y) - 1u);
            uint32_t free_val = *VIEW(uint32_t, free_addr);
            uint32_t max_val = *VIEW(uint32_t, max_addr);
            ON_STACK(12) {
                *EDIT(uint32_t, IN_FRAME(0)) = STR_MEM_FMT;
                *EDIT(uint32_t, IN_FRAME(4)) = free_val;
                *EDIT(uint32_t, IN_FRAME(8)) = max_val;
                b5_call0(c, FN_DBG_PRINTF);
            }
        }
        *EDIT(uint32_t, self + 0x2B2E0u) = 1u;
    } else if (*VIEW(uint32_t, self + 0x2B2E0u) != 0u) {
        b5_call4(c, FN_DBG_CLEAR_RECT,
                 *VIEW(uint32_t, CKAMUI_DBG_CUR_X) - 10u,
                 *VIEW(uint32_t, CKAMUI_DBG_CUR_Y) - 1u, 18u, 1u);
        /* Original clears +0x2B2DC (not +0x2B2E0) here; preserved verbatim. */
        *EDIT(uint32_t, self + 0x2B2DCu) = 0u;
    }
}
PORT(8c0af260) { ckamui_draw_debug_overlay(c, c->r[4], c->r[5]); }

/* 0x8C0AF9A0: unused screenshot/hook stub */
static void ckamui_noop(kr_ctx *c) {
    ENTER(0x8c0af9a0u);
}
PORT(8c0af9a0) { ckamui_noop(c); }

/* 0x8C0AF3E0: CKamui::EndFrame(flip_now) */
static void ckamui_end_frame(kr_ctx *c, uint32_t self, uint32_t flip_now) {
    ENTER(0x8c0af3e0u);
    FRAME(24);
    if (*VIEW(uint32_t, self + 0x2B27Cu) != 0u) {
        kr_setf(c, 4, 0.8f);
        b5_call0(c, FN_DRAW_WIREFRAME_BAR);
    }
    if (*VIEW(uint32_t, self + 0x2B2A0u) != 0u) {
        b5_call2(c, FN_DBG_SET_CURSOR, 0u, 0u);
        if (*VIEW(int8_t, self + 0x2B280u) != 0) {
            ON_STACK(4) {
                *EDIT(uint32_t, IN_FRAME(0)) = self + 0x2B280u;
                b5_call0(c, FN_DBG_PRINTF);
            }
        }
        ON_STACK(4) {
            *EDIT(uint32_t, IN_FRAME(0)) = 64u;
            kr_setf(c, 4, 1.0f);
            kr_setf(c, 5, 0.0f);
            kr_setf(c, 6, 0.0f);
            kr_setf(c, 7, 1.0f);
            kr_setf(c, 8, 1.0f);
            b5_call4(c, FN_DRAW_DEBUG_TEX, *VIEW(uint32_t, self + 0x2B2A0u), 10u, 10u, 64u);
        }
    }
    b5_call0(c, FN_POLY_FLUSH);
    ckamui_draw_debug_overlay(c, self, flip_now);
    b5_call1(c, FN_DBG_FLUSH, self + 604u);
    b5_call1(c, KM_END_PASS, self + 604u);
    b5_call1(c, KM_RENDER, flip_now == 0u ? 1u : 0u);
    b5_call1(c, KM_END_SCENE, self + 12u);
    if (*VIEW(uint32_t, self + 0x2B2A4u) != 0u) {
        *EDIT(uint32_t, self + 0x2B2A4u) = 0u;
        ckamui_noop(c);
    }
}
PORT(8c0af3e0) { ckamui_end_frame(c, c->r[4], c->r[5]); }

/* 0x8C0AF780: finish pass and render scene into the offscreen texture surface */
static void ckamui_render_to_texture(kr_ctx *c, uint32_t self) {
    ENTER(0x8c0af780u);
    FRAME(12);
    b5_call0(c, FN_POLY_FLUSH);
    if (*VIEW(uint32_t, self + 0x2B2D4u) != 0u) {
        b5_call1(c, KM_END_PASS, self + 604u);
        b5_call2(c, KM_RENDER_TEXTURE, self + 0x2B2ACu, 0u);
        b5_call1(c, KM_END_SCENE, self + 12u);
    }
}
PORT(8c0af780) { ckamui_render_to_texture(c, c->r[4]); }

/* 0x8C0AF920: set debug texture preview + 31-character padded banner label */
static void ckamui_set_overlay_text(kr_ctx *c, uint32_t self, uint32_t tex, uint32_t text) {
    ENTER(0x8c0af920u);
    FRAME(20);
    *EDIT(uint32_t, self + 0x2B2A0u) = tex;
    uint32_t dst = self + 0x2B280u;
    for (int32_t i = 0; ; ) {
        if (text) {
            int8_t ch = *VIEW(int8_t, text);
            if (ch != 0) {
                *EDIT(int8_t, dst) = ch;
                text++;
            } else {
                *EDIT(int8_t, dst) = ' ';
            }
        } else {
            *EDIT(int8_t, dst) = ' ';
        }
        dst++;
        i++;
        if (i > 30) break;
        SPEND(14);
    }
    *EDIT(int8_t, self + 0x2B29Fu) = 0;
    b5_call2(c, FN_DBG_SET_CURSOR, 0u, 0u);
    ON_STACK(4) {
        *EDIT(uint32_t, IN_FRAME(0)) = self + 0x2B280u;
        b5_call0(c, FN_DBG_PRINTF);
    }
}
PORT(8c0af920) { ckamui_set_overlay_text(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0AF9C0: atexit destructor thunk for global CKamui singleton */
static void ckamui_global_dtor(kr_ctx *c) {
    ENTER(0x8c0af9c0u);
    FRAME(8);
    ckamui_dtor(c, CKAMUI_SINGLETON, 2u);
}
PORT(8c0af9c0) { ckamui_global_dtor(c); }

/* 0x8C0AFA00: __do_global_ctors constructor thunk for global CKamui singleton */
static void ckamui_global_ctor(kr_ctx *c) {
    ENTER(0x8c0afa00u);
    FRAME(8);
    ckamui_ctor(c, CKAMUI_SINGLETON);
}
PORT(8c0afa00) { ckamui_global_ctor(c); }

/* 0x8C0AFB20: GCC RTTI type_info accessor for class CKamui ("6CKamui") */
static uint32_t ckamui_typeinfo(kr_ctx *c) {
    ENTER(0x8c0afb20u);
    FRAME(12);
    if (*VIEW(uint32_t, CKAMUI_TYPEINFO_NODE) == 0u) {
        b5_call2(c, B5_TYPEINFO_INIT, CKAMUI_TYPEINFO_NODE, CKAMUI_TYPEINFO_NAME);
    }
    return CKAMUI_TYPEINFO_NODE;
}
PORT(8c0afb20) { c->r[0] = ckamui_typeinfo(c); }
