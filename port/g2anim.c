/* OpenMagicalRacingTour's port: G2Anim animation channel codecs and Backpack item pools.
 *
 * Covers reached routines in 0x8C06DDA0..0x8C06F19F (excluding 0x8C06E3A0 and 0x8C06E3E0
 * which already live in port/maths.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b2_common.h"

/* ---- G2Anim addresses & constants ----------------------------------------------------------- */

#define G2ANIM_SEG_POOL_ADDR         0x8C1CE0CCu
#define G2ANIM_CHAN_POOL_ADDR        0x8C1CE0DCu
#define G2ANIM_ADPCM_INDEX_TABLE     0x8C13CB40u
#define G2ANIM_ADPCM_STEP_TABLE      0x8C13CB50u
#define G2ANIM_CHAN_INIT_TABLE       0x8C13CBD0u
#define G2ANIM_ERR_MAX_ACTIVE_STR    0x8C117D10u

#define G2ANIM_BITSTREAM_INIT_ADDR   0x8C06E3A0u
#define G2ANIM_BITSTREAM_READ3_ADDR  0x8C06E3E0u
#define G2ANIM_DECODE_RAW_ADDR       0x8C06E4E0u
#define G2ANIM_DECODE_CONST_ADDR     0x8C06E520u
#define G2ANIM_DECODE_ADPCM_ADDR     0x8C06E540u
#define G2ANIM_DECODE_LINEAR_ADDR    0x8C06E660u

#define POOL_INIT_ADDR               0x8C097360u
#define POOL_ALLOC_ADDR              0x8C097400u
#define POOL_FREE_ADDR               0x8C097440u
#define DEBUG_STAT_ADD_ADDR          0x8C06C980u
#define DEBUG_STAT_RESET_ADDR        0x8C06C9C0u

/* ---- Backpack globals & assert strings ------------------------------------------------------ */

#define BP_LIST_HEAD_ADDR            0x8C13CBECu
#define BP_POOL0_START_ADDR          0x8C13CBF0u
#define BP_POOL0_FREE_ADDR           0x8C13CBF4u
#define BP_POOL0_END_ADDR            0x8C13CBF8u
#define BP_POOL1_HEAD_ADDR           0x8C13CBFCu
#define BP_POOL1_START_ADDR          0x8C13CC00u
#define BP_POOL1_FREE_ADDR           0x8C13CC04u
#define BP_POOL1_END_ADDR            0x8C13CC08u
#define BP_UNUSED_COUNTER_ADDR       0x8C13CC0Cu

#define ASSERT_STUB_A_ADDR           0x8C085B40u
#define ASSERT_STUB_B_ADDR           0x8C085B80u
#define INSTANCE_BIRTH_OBJ_ADDR      0x8C087E00u

/* ---- Forward declarations (intra-module calls) ---------------------------------------------- */

static void g2anim_init_keylist(kr_ctx *c, uint32_t anim, uint32_t model, uint32_t keylist);
static void g2anim_alloc_seg_blocks(kr_ctx *c, uint32_t anim, uint32_t model);
static void g2anim_alloc_chan_blocks(kr_ctx *c, uint32_t anim, int32_t count);
static void g2anim_free_seg_blocks(kr_ctx *c, uint32_t head);
static void g2anim_free_chan_blocks(kr_ctx *c, uint32_t head);
static int32_t g2anim_max_active_channels(kr_ctx *c, uint32_t keylist_table, int16_t count);
static void g2anim_chan_init_dispatch(kr_ctx *c, uint32_t stream_addr, uint32_t chan_addr);

static uint32_t backpack_find(kr_ctx *c, uint32_t owner);
static void backpack_unlink_item(kr_ctx *c, uint32_t bp, uint32_t item);
static int32_t backpack_can_use(kr_ctx *c);
static int32_t backpack_check_item_ready(kr_ctx *c, uint32_t item);
static uint32_t backpack_alloc_node(kr_ctx *c, uint32_t is_backpack);
static void backpack_free_node(kr_ctx *c, uint32_t node);

/* =============================================================================================
 * G2Anim (0x8C06DDA0..0x8C06E85F)
 * ============================================================================================= */

/* 0x8C06DDA0: G2Anim_Install() */
static void g2anim_install(kr_ctx *c) {
    ENTER(0x8c06dda0u);
    FRAME(12);
    c->r[4] = G2ANIM_CHAN_POOL_ADDR;
    c->r[5] = 128u;
    c->r[6] = 68u;
    CALL(POOL_INIT_ADDR);

    c->r[4] = G2ANIM_SEG_POOL_ADDR;
    c->r[5] = 96u;
    c->r[6] = 20u;
    CALL(POOL_INIT_ADDR);

    c->r[4] = 5u;
    CALL(DEBUG_STAT_RESET_ADDR);
}
PORT(8c06dda0) { g2anim_install(c); }

/* 0x8C06DE00: G2Anim_AttachInstance(instance) -> 1 if attached, 0 if pool exhausted */
static uint32_t g2anim_attach_instance(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c06de00u);
    FRAME(24);
    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    uint32_t model_list = *VIEW(uint32_t, obj + 0x10u);
    uint32_t model = *VIEW(uint32_t, model_list);
    int16_t num_anims = *VIEW(int16_t, obj + 0x0Eu);
    uint32_t anim_list = *VIEW(uint32_t, obj + 0x14u);

    int16_t max_chans = (int16_t)g2anim_max_active_channels(c, anim_list, num_anims);
    *EDIT(int16_t, inst + 0x9Cu) = max_chans;

    uint32_t chan_cap = (uint32_t)(*VIEW(uint16_t, G2ANIM_CHAN_POOL_ADDR + 4u) -
                                   *VIEW(uint16_t, G2ANIM_CHAN_POOL_ADDR + 2u)) << 3;
    if ((int32_t)max_chans > (int32_t)chan_cap) return 0u;

    uint32_t seg_cap = (uint32_t)(*VIEW(uint16_t, G2ANIM_SEG_POOL_ADDR + 4u) -
                                  *VIEW(uint16_t, G2ANIM_SEG_POOL_ADDR + 2u)) << 3;
    int16_t num_segs = *VIEW(int16_t, model + 6u);
    if ((int32_t)num_segs > (int32_t)seg_cap) return 0u;

    g2anim_alloc_seg_blocks(c, inst, model);
    g2anim_alloc_chan_blocks(c, inst, *VIEW(int16_t, inst + 0x9Cu));
    g2anim_init_keylist(c, inst, model, *VIEW(uint32_t, anim_list));
    return 1u;
}
PORT(8c06de00) { c->r[0] = g2anim_attach_instance(c, c->r[4]); }

/* 0x8C06DEC0: G2Anim_SwitchKeylist(instance, model, keylist) */
static void g2anim_switch_keylist(kr_ctx *c, uint32_t inst, uint32_t model, uint32_t keylist) {
    ENTER(0x8c06dec0u);
    FRAME(24);
    int32_t need = (int32_t)(*VIEW(int16_t, keylist)) + 7;
    if (need < 0) need += 7;
    int32_t need_blocks = need >> 3;

    int32_t max_ch = (int32_t)(*VIEW(int16_t, inst + 0x9Cu));
    int32_t have = max_ch + 7;
    if (have < 0) have += 7;
    int32_t have_blocks = have >> 3;

    if (need_blocks > have_blocks) {
        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = G2ANIM_ERR_MAX_ACTIVE_STR;
            CALL(B2_LIB_PRINTF);
        }
        int16_t cur_anim = *VIEW(int16_t, inst + 0x86u);
        *EDIT(int16_t, inst + 0x6Eu) = cur_anim;
        uint32_t anim_list = *VIEW(uint32_t, obj + 0x14u);
        keylist = *VIEW(uint32_t, anim_list + ((uint32_t)(uint16_t)cur_anim << 2));
    }

    *EDIT(int16_t, inst + 0x86u) = *VIEW(int16_t, inst + 0x6Eu);
    g2anim_init_keylist(c, inst, model, keylist);
    *EDIT(int16_t, inst + 0x76u) = 0;
}
PORT(8c06dec0) { g2anim_switch_keylist(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C06DF60: G2Anim_Free(instance) */
static void g2anim_free(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c06df60u);
    FRAME(12);
    g2anim_free_chan_blocks(c, *VIEW(uint32_t, inst + 0x98u));
    g2anim_free_seg_blocks(c, *VIEW(uint32_t, inst + 0x94u));
}
PORT(8c06df60) { g2anim_free(c, c->r[4]); }

/* 0x8C06DFA0: G2Anim_ResetKeylist(instance, model, keylist) */
static void g2anim_reset_keylist(kr_ctx *c, uint32_t inst, uint32_t model, uint32_t keylist) {
    ENTER(0x8c06dfa0u);
    FRAME(72);
    uint32_t stream_addr = IN_FRAME(0);
    *EDIT(uint32_t, stream_addr + 0u) = *VIEW(uint32_t, keylist + 8u);
    *EDIT(uint32_t, stream_addr + 8u) = keylist;

    int32_t num_segs = (int32_t)(*VIEW(int16_t, model + 6u));
    uint32_t seg_block = *VIEW(uint32_t, inst + 0x94u);
    uint32_t chan_block = *VIEW(uint32_t, inst + 0x98u);
    uint32_t seg_ptr = seg_block + 4u;
    uint32_t chan_ptr = chan_block + 4u;
    int32_t seg_left = 8;
    int32_t chan_left = 8;

    if (num_segs > 0) {
        for (int32_t i = 0; ; ) {
            int32_t mask = (int32_t)(*VIEW(int16_t, seg_ptr));
            seg_ptr += 2u;
            seg_left--;
            if (mask != 0) {
                for (;;) {
                    if (mask & 1) {
                        g2anim_chan_init_dispatch(c, stream_addr, chan_ptr);
                        chan_ptr += 8u;
                        chan_left--;
                        if (chan_left == 0) {
                            chan_block = *VIEW(uint32_t, chan_block);
                            if (chan_block != 0u) {
                                chan_ptr = chan_block + 4u;
                                chan_left = 8;
                            }
                        }
                    }
                    mask >>= 1;
                    if (mask == 0) break;
                    SPEND(25);
                }
            }
            if (seg_left == 0) {
                seg_block = *VIEW(uint32_t, seg_block);
                if (seg_block != 0u) {
                    seg_ptr = seg_block + 4u;
                    seg_left = 8;
                }
            }
            i++;
            if (i >= num_segs) break;
            SPEND(45);
        }
    }
    *EDIT(int16_t, inst + 0x76u) = 0;
}
PORT(8c06dfa0) { g2anim_reset_keylist(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C06E060: G2Anim_InitKeylist(instance, model, keylist) */
static void g2anim_init_keylist(kr_ctx *c, uint32_t inst, uint32_t model, uint32_t keylist) {
    ENTER(0x8c06e060u);
    FRAME(136);
    uint32_t stream_addr = IN_FRAME(0);
    uint32_t bs_rot_addr = IN_FRAME(24);
    uint32_t bs_trans_addr = IN_FRAME(36);
    uint32_t bs_scale_addr = IN_FRAME(48);

    uint32_t seg_block = *VIEW(uint32_t, inst + 0x94u);
    uint32_t chan_block = *VIEW(uint32_t, inst + 0x98u);
    uint32_t seg_ptr = seg_block + 4u;
    uint32_t chan_ptr = chan_block + 4u;
    int32_t seg_left = 8;
    int32_t chan_left = 8;

    int32_t num_segs = (int32_t)(*VIEW(int16_t, model + 6u));
    int32_t track_bits = ((num_segs * 3) + 7) & ~7;
    uint32_t flag_buf = *VIEW(uint32_t, keylist + 4u);
    int32_t hdr = (int32_t)(*VIEW(int8_t, flag_buf));
    int32_t bit_off = 8;

    if (hdr & 1) {
        c->r[4] = flag_buf;
        c->r[5] = (uint32_t)bit_off;
        c->r[6] = bs_rot_addr;
        CALL(G2ANIM_BITSTREAM_INIT_ADDR);
        bit_off = track_bits + 8;
    } else {
        *EDIT(uint32_t, bs_rot_addr) = 0u;
    }

    if (hdr & 2) {
        c->r[4] = *VIEW(uint32_t, keylist + 4u);
        c->r[5] = (uint32_t)bit_off;
        c->r[6] = bs_trans_addr;
        CALL(G2ANIM_BITSTREAM_INIT_ADDR);
        bit_off += track_bits;
    } else {
        *EDIT(uint32_t, bs_trans_addr) = 0u;
    }

    if (hdr & 4) {
        c->r[4] = *VIEW(uint32_t, keylist + 4u);
        c->r[5] = (uint32_t)bit_off;
        c->r[6] = bs_scale_addr;
        CALL(G2ANIM_BITSTREAM_INIT_ADDR);
    } else {
        *EDIT(uint32_t, bs_scale_addr) = 0u;
    }

    *EDIT(uint32_t, stream_addr + 0u) = *VIEW(uint32_t, keylist + 8u);
    *EDIT(uint32_t, stream_addr + 8u) = keylist;

    if (num_segs > 0) {
        for (int32_t seg = 0; ; ) {
            c->r[4] = bs_rot_addr;
            CALL(G2ANIM_BITSTREAM_READ3_ADDR);
            uint32_t rbits = c->r[0];

            c->r[4] = bs_scale_addr;
            CALL(G2ANIM_BITSTREAM_READ3_ADDR);
            uint32_t sbits = c->r[0];

            c->r[4] = bs_trans_addr;
            CALL(G2ANIM_BITSTREAM_READ3_ADDR);
            uint32_t tbits = c->r[0];

            uint32_t mask = rbits | (sbits << 3) | (tbits << 6);
            *EDIT(uint16_t, seg_ptr) = (uint16_t)mask;
            seg_ptr += 2u;
            seg_left--;
            seg++;

            if (mask != 0u) {
                for (;;) {
                    if (mask & 1u) {
                        g2anim_chan_init_dispatch(c, stream_addr, chan_ptr);
                        chan_ptr += 8u;
                        chan_left--;
                        if (chan_left == 0) {
                            chan_block = *VIEW(uint32_t, chan_block);
                            if (chan_block != 0u) {
                                chan_ptr = chan_block + 4u;
                                chan_left = 8;
                            }
                        }
                    }
                    mask >>= 1;
                    if (mask == 0u) break;
                    SPEND(26);
                }
            }

            if (seg_left == 0) {
                seg_block = *VIEW(uint32_t, seg_block);
                if (seg_block != 0u) {
                    seg_ptr = seg_block + 4u;
                    seg_left = 8;
                }
            }
            if (seg >= num_segs) break;
            SPEND(79);
        }
    }
}
PORT(8c06e060) { g2anim_init_keylist(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C06E240: G2Anim_AllocSegBlocks(instance, model) */
static void g2anim_alloc_seg_blocks(kr_ctx *c, uint32_t inst, uint32_t model) {
    ENTER(0x8c06e240u);
    FRAME(24);
    int32_t left = (int32_t)(*VIEW(int16_t, model + 6u));
    uint32_t link = inst + 0x94u;
    if (left > 0) {
        for (;;) {
            c->r[4] = G2ANIM_SEG_POOL_ADDR;
            CALL(POOL_ALLOC_ADDR);
            uint32_t blk = c->r[0];
            *EDIT(uint32_t, link) = blk;
            link = blk;
            left -= 8;
            if (left <= 0) break;
            SPEND(8);
        }
    }
    *EDIT(uint32_t, link) = 0u;
}
PORT(8c06e240) { g2anim_alloc_seg_blocks(c, c->r[4], c->r[5]); }

/* 0x8C06E2A0: G2Anim_AllocChanBlocks(instance, numChannels) */
static void g2anim_alloc_chan_blocks(kr_ctx *c, uint32_t inst, int32_t count) {
    ENTER(0x8c06e2a0u);
    FRAME(28);
    uint32_t link = inst + 0x98u;
    if (count > 0) {
        for (;;) {
            c->r[4] = G2ANIM_CHAN_POOL_ADDR;
            CALL(POOL_ALLOC_ADDR);
            uint32_t blk = c->r[0];
            *EDIT(uint32_t, link) = blk;
            c->r[4] = 5u;
            c->r[5] = 1u;
            CALL(DEBUG_STAT_ADD_ADDR);
            link = *VIEW(uint32_t, link);
            count -= 8;
            if (count <= 0) break;
            SPEND(12);
        }
    }
    *EDIT(uint32_t, link) = 0u;
}
PORT(8c06e2a0) { g2anim_alloc_chan_blocks(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C06E300: G2Anim_FreeSegBlocks(head) */
static void g2anim_free_seg_blocks(kr_ctx *c, uint32_t head) {
    ENTER(0x8c06e300u);
    FRAME(20);
    if (head != 0u) {
        for (;;) {
            uint32_t next = *VIEW(uint32_t, head);
            c->r[4] = G2ANIM_SEG_POOL_ADDR;
            c->r[5] = head;
            CALL(POOL_FREE_ADDR);
            head = next;
            if (head == 0u) break;
            SPEND(7);
        }
    }
}
PORT(8c06e300) { g2anim_free_seg_blocks(c, c->r[4]); }

/* 0x8C06E340: G2Anim_FreeChanBlocks(head) */
static void g2anim_free_chan_blocks(kr_ctx *c, uint32_t head) {
    ENTER(0x8c06e340u);
    FRAME(24);
    if (head != 0u) {
        for (;;) {
            uint32_t next = *VIEW(uint32_t, head);
            c->r[4] = G2ANIM_CHAN_POOL_ADDR;
            c->r[5] = head;
            CALL(POOL_FREE_ADDR);
            c->r[4] = 5u;
            c->r[5] = (uint32_t)-1;
            CALL(DEBUG_STAT_ADD_ADDR);
            head = next;
            if (head == 0u) break;
            SPEND(11);
        }
    }
}
PORT(8c06e340) { g2anim_free_chan_blocks(c, c->r[4]); }

/* 0x8C06E460: G2Anim_MaxActiveChannels(keylist_table, num_anims) -> max channel count */
static int32_t g2anim_max_active_channels(kr_ctx *c, uint32_t keylist_table, int16_t count) {
    ENTER(0x8c06e460u);
    int32_t best = 0;
    if (count > 0) {
        int16_t i = 0;
        for (;;) {
            uint32_t kl = *VIEW(uint32_t, keylist_table);
            if (kl != 0u) {
                int32_t n = (int32_t)(*VIEW(int16_t, kl));
                if (n > best) best = n;
            }
            keylist_table += 4u;
            i = (int16_t)(i + 1);
            if (i >= count) break;
            SPEND(13);
        }
    }
    return best;
}
PORT(8c06e460) { c->r[0] = (uint32_t)g2anim_max_active_channels(c, c->r[4], (int16_t)c->r[5]); }

/* 0x8C06E4A0: G2Anim_ChanDecodeNext(stream) -> decoded s16 channel value */
static uint32_t g2anim_chan_decode_next(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c06e4a0u);
    FRAME(12);
    uint32_t chan = *VIEW(uint32_t, stream + 0x10u);
    uint32_t fn = *VIEW(uint32_t, chan + 4u);
    c->r[4] = stream;
    CALL(fn);
    uint32_t res = c->r[0];

    *EDIT(uint32_t, stream + 0x10u) = *VIEW(uint32_t, stream + 0x10u) + 8u;
    uint32_t rem = *VIEW(uint32_t, stream + 0x14u) - 1u;
    *EDIT(uint32_t, stream + 0x14u) = rem;
    if (rem == 0u) {
        uint32_t blk = *VIEW(uint32_t, stream + 0x0Cu);
        uint32_t next = *VIEW(uint32_t, blk);
        *EDIT(uint32_t, stream + 0x0Cu) = next;
        if (next != 0u) {
            *EDIT(uint32_t, stream + 0x10u) = next + 4u;
            *EDIT(uint32_t, stream + 0x14u) = 8u;
        }
    }
    return res;
}
PORT(8c06e4a0) { c->r[0] = g2anim_chan_decode_next(c, c->r[4]); }

/* 0x8C06E4E0: G2Anim_ChanDecodeRaw(stream) -> s16 keyframe value */
static int32_t g2anim_chan_decode_raw(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c06e4e0u);
    uint32_t data = *VIEW(uint32_t, stream);
    int32_t target = (int32_t)(*VIEW(int16_t, stream + 6u));
    int32_t val = (int32_t)(*VIEW(int16_t, data + (uint32_t)(target * 2)));
    uint32_t keylist = *VIEW(uint32_t, stream + 8u);
    int32_t key_count = (int32_t)(*VIEW(int16_t, keylist + 2u));
    *EDIT(uint32_t, stream) = data + (uint32_t)(key_count * 2);
    return val;
}
PORT(8c06e4e0) { c->r[0] = (uint32_t)g2anim_chan_decode_raw(c, c->r[4]); }

/* 0x8C06E520: G2Anim_ChanDecodeConst(stream) -> constant s16 value */
static int32_t g2anim_chan_decode_const(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c06e520u);
    *EDIT(uint32_t, stream) = *VIEW(uint32_t, stream) + 2u;
    uint32_t chan = *VIEW(uint32_t, stream + 0x10u);
    return (int32_t)(*VIEW(int16_t, chan + 2u));
}
PORT(8c06e520) { c->r[0] = (uint32_t)g2anim_chan_decode_const(c, c->r[4]); }

/* 0x8C06E540: G2Anim_ChanDecodeAdpcm(stream) -> decoded IMA-ADPCM s16 value */
static int32_t g2anim_chan_decode_adpcm(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c06e540u);
    uint32_t chan = *VIEW(uint32_t, stream + 0x10u);
    uint32_t data = *VIEW(uint32_t, stream);
    int32_t cur_key = (int32_t)(*VIEW(int16_t, stream + 4u));
    int32_t target_key = (int32_t)(*VIEW(int16_t, stream + 6u));
    int32_t idx = (int32_t)(*VIEW(int16_t, chan + 0u));
    int32_t sample = (int32_t)(*VIEW(int16_t, chan + 2u));
    uint32_t nibbles = data + 4u;

    if (cur_key < target_key) {
        for (;;) {
            uint16_t word = *VIEW(uint16_t, nibbles + (uint32_t)((cur_key >> 2) * 2));
            uint32_t nib = ((uint32_t)word >> ((cur_key & 3) << 2)) & 15u;
            uint32_t step = (uint32_t)(*VIEW(uint16_t, G2ANIM_ADPCM_STEP_TABLE + (uint32_t)(idx * 2)));
            int32_t adj = (int32_t)(*VIEW(int8_t, G2ANIM_ADPCM_INDEX_TABLE + nib));
            idx = (int16_t)(idx + adj);
            if (idx < 0) idx = 0;
            if (idx > 63) idx = 63;

            int neg = (nib & 8u) != 0u;
            uint32_t mag = nib & 7u;
            uint32_t delta = step >> 3;
            if (mag & 4u) delta = (uint16_t)(delta + step);
            if (mag & 2u) delta = (uint16_t)(delta + (step >> 1));
            if (mag & 1u) delta = (uint16_t)(delta + (step >> 2) + (step & 1u));

            if (neg) sample = (int16_t)(sample - (int32_t)delta);
            else sample = (int16_t)(sample + (int32_t)delta);

            cur_key++;
            if (cur_key >= target_key) break;
            SPEND(84);
        }
    }

    *EDIT(int16_t, chan + 0u) = (int16_t)idx;
    *EDIT(int16_t, chan + 2u) = (int16_t)sample;
    uint32_t keylist = *VIEW(uint32_t, stream + 8u);
    int32_t key_count = (int32_t)(*VIEW(int16_t, keylist + 2u));
    *EDIT(uint32_t, stream) = data + (uint32_t)((((key_count + 2) >> 2) * 2) + 4);
    return sample;
}
PORT(8c06e540) { c->r[0] = (uint32_t)g2anim_chan_decode_adpcm(c, c->r[4]); }

/* 0x8C06E660: G2Anim_ChanDecodeLinear(stream) -> piecewise-linear s16 value */
static int32_t g2anim_chan_decode_linear(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c06e660u);
    FRAME(32);
    uint32_t chan = *VIEW(uint32_t, stream + 0x10u);
    uint32_t data = *VIEW(uint32_t, stream);
    int32_t state = (int32_t)(*VIEW(int16_t, chan));
    int32_t seg = state >> 5;
    uint32_t pos = (uint32_t)(state & 31);
    int32_t cur_key = (int32_t)(*VIEW(int16_t, stream + 4u));
    int32_t target_key = (int32_t)(*VIEW(int16_t, stream + 6u));
    int32_t entry = (int32_t)(*VIEW(int16_t, data + (uint32_t)(seg * 2) + 4u));
    int32_t delta = entry >> 5;
    int32_t span = entry & 31;
    int32_t word_count = (int32_t)(*VIEW(int16_t, data)) & 0xFFF;

    if (cur_key < target_key) {
        for (;;) {
            pos = (uint16_t)(pos + 1u);
            if ((int32_t)pos == span) {
                *EDIT(int16_t, chan + 2u) = (int16_t)(delta + *VIEW(int16_t, chan + 2u));
                seg = (int16_t)(seg + 1);
                pos = 0u;
                int32_t next_entry = (int32_t)(*VIEW(int16_t, data + (uint32_t)(seg * 2) + 4u));
                delta = next_entry >> 5;
                span = next_entry & 31;
            }
            cur_key++;
            if (cur_key >= (int32_t)(*VIEW(int16_t, stream + 6u))) break;
            SPEND(26);
        }
    }

    *EDIT(int16_t, chan) = (int16_t)((seg << 5) | (int32_t)pos);
    *EDIT(uint32_t, stream) = data + (uint32_t)(word_count * 2);
    int32_t base = (int32_t)(*VIEW(int16_t, chan + 2u));
    if (pos == 0u) return base;
    int32_t interp = b2_sdiv(c, (int32_t)pos * delta, span);
    return (int16_t)(interp + base);
}
PORT(8c06e660) { c->r[0] = (uint32_t)g2anim_chan_decode_linear(c, c->r[4]); }

/* 0x8C06E740: G2Anim_ChanInitRaw(stream, chan) */
static void g2anim_chan_init_raw(kr_ctx *c, uint32_t stream, uint32_t chan) {
    ENTER(0x8c06e740u);
    *EDIT(uint32_t, chan + 4u) = G2ANIM_DECODE_RAW_ADDR;
    uint32_t keylist = *VIEW(uint32_t, stream + 8u);
    int32_t key_count = (int32_t)(*VIEW(int16_t, keylist + 2u));
    *EDIT(uint32_t, stream) = *VIEW(uint32_t, stream) + (uint32_t)(key_count * 2);
}
PORT(8c06e740) { g2anim_chan_init_raw(c, c->r[4], c->r[5]); }

/* 0x8C06E760: G2Anim_ChanInitConst(stream, chan) */
static void g2anim_chan_init_const(kr_ctx *c, uint32_t stream, uint32_t chan) {
    ENTER(0x8c06e760u);
    uint32_t data = *VIEW(uint32_t, stream);
    int16_t raw = *VIEW(int16_t, data);
    *EDIT(uint32_t, stream) = data + 2u;
    int16_t val = (int16_t)((uint32_t)(int32_t)(int16_t)(raw << 3) >> 3);
    *EDIT(int16_t, chan + 2u) = val;
    *EDIT(uint32_t, chan + 4u) = G2ANIM_DECODE_CONST_ADDR;
}
PORT(8c06e760) { g2anim_chan_init_const(c, c->r[4], c->r[5]); }

/* 0x8C06E7A0: G2Anim_ChanInitAdpcm(stream, chan) */
static void g2anim_chan_init_adpcm(kr_ctx *c, uint32_t stream, uint32_t chan) {
    ENTER(0x8c06e7a0u);
    uint32_t data = *VIEW(uint32_t, stream);
    *EDIT(int16_t, chan + 0u) = (int16_t)(uint8_t)(*VIEW(int16_t, data));
    *EDIT(int16_t, chan + 2u) = *VIEW(int16_t, data + 2u);
    *EDIT(uint32_t, chan + 4u) = G2ANIM_DECODE_ADPCM_ADDR;
    uint32_t keylist = *VIEW(uint32_t, stream + 8u);
    int32_t key_count = (int32_t)(*VIEW(int16_t, keylist + 2u));
    *EDIT(uint32_t, stream) = data + (uint32_t)((((key_count + 2) >> 2) * 2) + 4);
}
PORT(8c06e7a0) { g2anim_chan_init_adpcm(c, c->r[4], c->r[5]); }

/* 0x8C06E7E0: G2Anim_ChanInitLinear(stream, chan) */
static void g2anim_chan_init_linear(kr_ctx *c, uint32_t stream, uint32_t chan) {
    ENTER(0x8c06e7e0u);
    uint32_t data = *VIEW(uint32_t, stream);
    int32_t hdr = (int32_t)(*VIEW(int16_t, data));
    *EDIT(int16_t, chan + 2u) = *VIEW(int16_t, data + 2u);
    *EDIT(int16_t, chan + 0u) = 0;
    *EDIT(uint32_t, chan + 4u) = G2ANIM_DECODE_LINEAR_ADDR;
    *EDIT(uint32_t, stream) = data + (uint32_t)((hdr & 0xFFF) * 2);
}
PORT(8c06e7e0) { g2anim_chan_init_linear(c, c->r[4], c->r[5]); }

/* 0x8C06E820: G2Anim_ChanInitDispatch(stream, chan) */
static void g2anim_chan_init_dispatch(kr_ctx *c, uint32_t stream, uint32_t chan) {
    ENTER(0x8c06e820u);
    FRAME(8);
    uint32_t data = *VIEW(uint32_t, stream);
    uint32_t codec = ((uint32_t)(*VIEW(uint16_t, data)) >> 12) & 0xEu;
    if (codec == 0xEu) codec = 0u;
    uint32_t fn = *VIEW(uint32_t, G2ANIM_CHAN_INIT_TABLE + (codec << 2));
    c->r[4] = stream;
    c->r[5] = chan;
    CALL(fn);
}
PORT(8c06e820) { g2anim_chan_init_dispatch(c, c->r[4], c->r[5]); }

/* =============================================================================================
 * Backpack (0x8C06E860..0x8C06F19F)
 * ============================================================================================= */

/* 0x8C06E860: BACKPACK_Init(pool0, size0, pool1, size1) */
static void backpack_init(kr_ctx *c, uint32_t pool0, uint32_t size0, uint32_t pool1, uint32_t size1) {
    ENTER(0x8c06e860u);
    FRAME(40);
    if (pool0 == 0u || pool1 == 0u) {
        c->r[4] = 0x8C117D30u;
        c->r[5] = 0x8C117D50u;
        c->r[6] = 30u;
        CALL(ASSERT_STUB_B_ADDR);
    }

    *EDIT(uint32_t, BP_LIST_HEAD_ADDR) = 0u;
    *EDIT(uint32_t, BP_POOL0_START_ADDR) = pool0;
    *EDIT(uint32_t, BP_POOL0_FREE_ADDR) = pool0;
    *EDIT(uint32_t, BP_POOL0_END_ADDR) = pool0 + size0;
    *EDIT(uint32_t, BP_UNUSED_COUNTER_ADDR) = 0u;

    b2_memset(c, pool0, 0, size0);

    uint32_t count0 = (uint32_t)(((uint64_t)(size0 >> 2) * 0x24924925ULL) >> 32);
    uint32_t rem0 = count0 - 2u;
    uint32_t cur0 = *VIEW(uint32_t, BP_POOL0_FREE_ADDR);
    if (rem0 != 0xFFFFFFFFu) {
        for (;;) {
            uint32_t next = cur0 + 28u;
            *EDIT(uint32_t, cur0) = next;
            cur0 = next;
            rem0--;
            if (rem0 == 0xFFFFFFFFu) break;
            SPEND(7);
        }
    }

    *EDIT(uint32_t, BP_POOL1_HEAD_ADDR) = 0u;
    *EDIT(uint32_t, BP_POOL1_START_ADDR) = pool1;
    *EDIT(uint32_t, BP_POOL1_FREE_ADDR) = pool1;
    *EDIT(uint32_t, BP_POOL1_END_ADDR) = pool1 + size1;

    b2_memset(c, pool1, 0, size1);

    uint32_t count1 = (uint32_t)((((uint64_t)size1 * 0xAAAAAAABULL) >> 32) >> 5);
    uint32_t rem1 = count1 - 2u;
    uint32_t cur1 = *VIEW(uint32_t, BP_POOL1_FREE_ADDR);
    if (rem1 != 0xFFFFFFFFu) {
        for (;;) {
            uint32_t next = cur1 + 48u;
            *EDIT(uint32_t, cur1) = next;
            cur1 = next;
            rem1--;
            if (rem1 == 0xFFFFFFFFu) break;
            SPEND(7);
        }
    }
}
PORT(8c06e860) { backpack_init(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C06E9E0: BACKPACK_GetOrCreate(owner) -> backpack node */
static uint32_t backpack_get_or_create(kr_ctx *c, uint32_t owner) {
    ENTER(0x8c06e9e0u);
    FRAME(12);
    if (owner == 0u) CALL(ASSERT_STUB_A_ADDR);
    uint32_t bp = backpack_find(c, owner);
    if (bp != 0u) return bp;
    bp = backpack_alloc_node(c, 1u);
    if (bp == 0u) return 0u;
    *EDIT(uint32_t, bp + 0x14u) = owner;
    uint32_t head = *VIEW(uint32_t, BP_LIST_HEAD_ADDR);
    *EDIT(uint32_t, bp + 0u) = head;
    if (head != 0u) *EDIT(uint32_t, head + 4u) = bp;
    *EDIT(uint32_t, BP_LIST_HEAD_ADDR) = bp;
    return bp;
}
PORT(8c06e9e0) { c->r[0] = backpack_get_or_create(c, c->r[4]); }

/* 0x8C06EB40: BACKPACK_Find(owner) -> backpack node or 0 */
static uint32_t backpack_find(kr_ctx *c, uint32_t owner) {
    ENTER(0x8c06eb40u);
    FRAME(12);
    if (owner == 0u) CALL(ASSERT_STUB_A_ADDR);
    uint32_t node = *VIEW(uint32_t, BP_LIST_HEAD_ADDR);
    if (node != 0u) {
        for (;;) {
            if (*VIEW(uint32_t, node + 0x14u) == owner) return node;
            node = *VIEW(uint32_t, node);
            if (node == 0u) break;
            SPEND(6);
        }
    }
    return 0u;
}
PORT(8c06eb40) { c->r[0] = backpack_find(c, c->r[4]); }

/* 0x8C06EBA0: BACKPACK_UseItem(bp, item) */
static void backpack_use_item(kr_ctx *c, uint32_t bp, uint32_t item) {
    ENTER(0x8c06eba0u);
    FRAME(24);
    if (bp == 0u) CALL(ASSERT_STUB_B_ADDR);
    if (item == 0u) {
        item = *VIEW(uint32_t, bp + 8u);
        if (item == 0u) return;
    }
    if (backpack_check_item_ready(c, item) != 0) return;
    int16_t charges = *VIEW(int16_t, item + 0x1Au);
    if (charges > 0) *EDIT(int16_t, item + 0x1Au) = (int16_t)(charges - 1);
    int16_t prev_state = *VIEW(int16_t, item + 0x2Cu);
    *EDIT(int16_t, item + 0x2Cu) = 4;
    c->r[4] = *VIEW(uint32_t, bp + 0x14u);
    c->r[5] = *VIEW(uint32_t, item + 0x10u);
    CALL(INSTANCE_BIRTH_OBJ_ADDR);
    if (c->r[0] != 0u) {
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, item + 0x28u) = *VIEW(uint32_t, gt + 0x17DC4u);
    }
    *EDIT(int16_t, item + 0x2Cu) = prev_state;
}
PORT(8c06eba0) { backpack_use_item(c, c->r[4], c->r[5]); }

/* 0x8C06EC40: BACKPACK_FindItem(bp, name8_ptr) -> item node or 0 */
static uint32_t backpack_find_item(kr_ctx *c, uint32_t bp, uint32_t name_ptr) {
    ENTER(0x8c06ec40u);
    FRAME(28);
    if (name_ptr == 0u) CALL(ASSERT_STUB_A_ADDR);
    if (bp == 0u) CALL(ASSERT_STUB_B_ADDR);
    uint32_t lists[3] = {
        *VIEW(uint32_t, bp + 8u),
        *VIEW(uint32_t, bp + 12u),
        *VIEW(uint32_t, bp + 16u),
    };
    for (int i = 0; ; ) {
        uint32_t head = lists[i];
        uint32_t cur = head;
        if (cur != 0u) {
            uint32_t want0 = *VIEW(uint32_t, name_ptr);
            for (;;) {
                if (*VIEW(uint32_t, cur + 8u) == want0 &&
                    *VIEW(uint32_t, cur + 12u) == *VIEW(uint32_t, name_ptr + 4u)) {
                    return cur;
                }
                cur = *VIEW(uint32_t, cur);
                if (cur == head || cur == 0u) break;
                SPEND(15);
            }
        }
        i++;
        if (i > 2) break;
        SPEND(25);
    }
    return 0u;
}
PORT(8c06ec40) { c->r[0] = backpack_find_item(c, c->r[4], c->r[5]); }

/* 0x8C06ECE0: BACKPACK_CanUse() -> 1 */
static int32_t backpack_can_use(kr_ctx *c) {
    ENTER(0x8c06ece0u);
    return 1;
}
PORT(8c06ece0) { c->r[0] = (uint32_t)backpack_can_use(c); }

/* 0x8C06EE60: BACKPACK_RemoveAndFreeItem(bp, item) */
static void backpack_remove_and_free_item(kr_ctx *c, uint32_t bp, uint32_t item) {
    ENTER(0x8c06ee60u);
    FRAME(12);
    if (item == 0u && bp == 0u) return;
    backpack_unlink_item(c, bp, item);
    backpack_free_node(c, item);
}
PORT(8c06ee60) { backpack_remove_and_free_item(c, c->r[4], c->r[5]); }

/* 0x8C06EF20: BACKPACK_MoveItemToList(bp, item, list_id) */
static void backpack_move_item_to_list(kr_ctx *c, uint32_t bp, uint32_t item, int16_t list_id) {
    ENTER(0x8c06ef20u);
    FRAME(24);
    if (list_id == *VIEW(int16_t, item + 0x2Cu)) return;
    uint32_t head_addr = 0u;
    if (list_id == 1) head_addr = bp + 8u;
    else if (list_id == 2) head_addr = bp + 12u;
    else if (list_id == 3) head_addr = bp + 16u;
    if (head_addr == 0u) return;

    if (*VIEW(int16_t, item + 0x2Cu) != 0) backpack_unlink_item(c, bp, item);

    uint32_t head = *VIEW(uint32_t, head_addr);
    if (head != 0u) {
        uint32_t tail = *VIEW(uint32_t, head + 4u);
        *EDIT(uint32_t, tail + 0u) = item;
        *EDIT(uint32_t, item + 4u) = tail;
        *EDIT(uint32_t, head + 4u) = item;
        *EDIT(uint32_t, item + 0u) = head;
    } else {
        *EDIT(uint32_t, item + 0u) = item;
        *EDIT(uint32_t, item + 4u) = item;
    }
    *EDIT(uint32_t, head_addr) = item;
    *EDIT(int16_t, item + 0x2Cu) = list_id;
}
PORT(8c06ef20) { backpack_move_item_to_list(c, c->r[4], c->r[5], (int16_t)c->r[6]); }

/* 0x8C06EFE0: BACKPACK_UnlinkItem(bp, item) */
static void backpack_unlink_item(kr_ctx *c, uint32_t bp, uint32_t item) {
    ENTER(0x8c06efe0u);
    int16_t list_id = *VIEW(int16_t, item + 0x2Cu);
    uint32_t head_addr = 0u;
    if (list_id == 1) head_addr = bp + 8u;
    else if (list_id == 2) head_addr = bp + 12u;
    else if (list_id == 3) head_addr = bp + 16u;
    if (head_addr == 0u) return;

    uint32_t next = *VIEW(uint32_t, item + 0u);
    uint32_t prev = *VIEW(uint32_t, item + 4u);
    *EDIT(uint32_t, prev + 0u) = next;
    *EDIT(uint32_t, next + 4u) = prev;
    *EDIT(int16_t, item + 0x2Cu) = 0;
    if (*VIEW(uint32_t, head_addr) == item) {
        *EDIT(uint32_t, head_addr) = (item == next) ? 0u : next;
    }
}
PORT(8c06efe0) { backpack_unlink_item(c, c->r[4], c->r[5]); }

/* 0x8C06F060: BACKPACK_CheckItemReady(unused, item) -> 0 ready, 1 empty/null, -1 cooldown */
static int32_t backpack_check_item_ready(kr_ctx *c, uint32_t item) {
    ENTER(0x8c06f060u);
    FRAME(12);
    if (item == 0u || *VIEW(int16_t, item + 0x1Au) == 0) return 1;
    if (backpack_can_use(c) == 0) return -1;
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t now = *VIEW(uint32_t, gt + 0x17DC4u);
    uint32_t ready_at = *VIEW(uint32_t, item + 0x28u) + (uint32_t)(int32_t)(*VIEW(int16_t, item + 0x2Eu));
    return (now >= ready_at) ? 0 : -1;
}
PORT(8c06f060) { c->r[0] = (uint32_t)backpack_check_item_ready(c, c->r[5]); }

/* 0x8C06F0C0: BACKPACK_AllocNode(unused, is_backpack) -> zeroed node or 0 */
static uint32_t backpack_alloc_node(kr_ctx *c, uint32_t is_backpack) {
    ENTER(0x8c06f0c0u);
    if (is_backpack != 0u) {
        uint32_t node = *VIEW(uint32_t, BP_POOL0_FREE_ADDR);
        if (node == 0u) return 0u;
        *EDIT(uint32_t, BP_POOL0_FREE_ADDR) = *VIEW(uint32_t, node);
        memset(kr_port_edit(node, 28u), 0, 28u);
        return node;
    }
    uint32_t node = *VIEW(uint32_t, BP_POOL1_FREE_ADDR);
    if (node == 0u) return 0u;
    *EDIT(uint32_t, BP_POOL1_FREE_ADDR) = *VIEW(uint32_t, node);
    memset(kr_port_edit(node, 48u), 0, 48u);
    return node;
}
PORT(8c06f0c0) { c->r[0] = backpack_alloc_node(c, c->r[5]); }

/* 0x8C06F160: BACKPACK_FreeNode(node) */
static void backpack_free_node(kr_ctx *c, uint32_t node) {
    ENTER(0x8c06f160u);
    uint32_t pool_free = BP_POOL1_FREE_ADDR;
    if (node >= *VIEW(uint32_t, BP_POOL0_START_ADDR) &&
        node < *VIEW(uint32_t, BP_POOL0_END_ADDR)) {
        pool_free = BP_POOL0_FREE_ADDR;
    }
    *EDIT(uint32_t, node + 0u) = *VIEW(uint32_t, pool_free);
    *EDIT(uint32_t, node + 4u) = 0u;
    *EDIT(uint32_t, pool_free) = node;
}
PORT(8c06f160) { backpack_free_node(c, c->r[4]); }
