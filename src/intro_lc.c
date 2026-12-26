#include "global.h"
#include "main.h"
#include "palette.h"
#include "scanline_effect.h"
#include "sprite.h"
#include "task.h"
#include "title_screen.h"
#include "libgcnmultiboot.h"
#include "malloc.h"
#include "gpu_regs.h"
#include "link.h"
#include "multiboot_pokemon_colosseum.h"
#include "load_save.h"
#include "save.h"
#include "new_game.h"
#include "m4a.h"
#include "decompress.h"
#include "constants/songs.h"
#include "trig.h"
#include "intro.h"
#include "graphics.h"
#include "sound.h"
#include "constants/rgb.h"

/*
    The intro is grouped into the following scenes
    Scene 0. Copyright screen
    Scene 1. Ditto/Game Freak logo drops in, LAZ presents
    Scene 2. Crystal intro (GBC port): Unowns, Suicune

    After this it progresses to the title screen
*/

// Scene 1 main tasks
static void Task_Scene1_DittoLogo(u8);
static void Task_Scene1_DittoAnimation(u8);
static void Task_Scene1_End(u8);

// Scene 1 supplemental functions
static void IntroResetGpuRegs(void);
static void ShowLazText(void);
static void ShowPresentsText(void);
static void SpriteCB_DittoBounce(struct Sprite *);

// Crystal intro (GBC port) main task chain
static void Task_CrystalScene_UnownA_Load(u8);
static void Task_CrystalScene_UnownA(u8);
static void Task_CrystalScene_Panorama1_Load(u8);
static void Task_CrystalScene_Panorama1(u8);
static void Task_CrystalScene_UnownHI_Load(u8);
static void Task_CrystalScene_UnownHI(u8);
static void Task_CrystalScene_SuicuneRun_Load(u8);
static void Task_CrystalScene_SuicuneRun(u8);
static void Task_CrystalScene_Grass_Load(u8);
static void Task_CrystalScene_Grass(u8);
static void Task_CrystalScene_Unowns_Load(u8);
static void Task_CrystalScene_Unowns(u8);
static void Task_CrystalScene_Approach_Load(u8);
static void Task_CrystalScene_Approach(u8);
static void Task_CrystalScene_Jump_Load(u8);
static void Task_CrystalScene_Jump(u8);
static void Task_CrystalScene_Close_Load(u8);
static void Task_CrystalScene_Close(u8);
static void Task_CrystalScene_Back_Load(u8);
static void Task_CrystalScene_Back(u8);
static void Task_CrystalScene_Silhouette(u8);

// Crystal intro sprite callbacks
static void SpriteCB_CrystalPulse(struct Sprite *);
static void SpriteCB_CrystalSuicune(struct Sprite *);
static void SpriteCB_CrystalHop(struct Sprite *);
static void SpriteCB_CrystalUnownBack(struct Sprite *);

static void MainCB2_EndIntro(void);

enum
{
    COPYRIGHT_INITIALIZE,
    COPYRIGHT_EMULATOR_BLEND,
    COPYRIGHT_START_FADE = 140,
    COPYRIGHT_START_INTRO,
};

#define TAG_DITTO_GAMEFREAK_TILESHEET 2004

// Crystal intro sprite tags
#define TAG_LC_SUICUNE 3000
#define TAG_LC_PICHU 3001
#define TAG_LC_WOOPER 3002
#define TAG_LC_UNOWN 3003
#define TAG_LC_PULSE 3004

#define COLOSSEUM_GAME_CODE 0x65366347 // "Gc6e" in ASCII

// Used by various tasks and sprites
#define tState data[0]
#define sState data[0]

/*
    gIntroFrameCounter is used as a persistent timer throughout the
    intro cinematic. At various points it's used to determine when
    to trigger actions or progress through the cutscene.
    The values for these are defined contiguously below.
*/
#define DITTO_FALL_END_Y 50
#define DITTO_BOUNCE_HEIGHT 96
#define DITTO_BOUNCE_DECREMENT 48
#define DITTO_BOUNCE_SINE_START 192   // 48/64ths of a circle on GBC: the top of the sine wave
#define DITTO_ANIM_FRAME_DITTO 7      // first tilesheet frame with the ditto at rest; the transform follows
#define DITTO_TRANSFORM_DELAY 32      // frames between landing and the transform anim starting
#define TIMER_LC_LOGO_END 380 // When the Ditto logo/LAZ screen fades into the Crystal intro
#define LAZ_BG_SCREENBASE 31
#define LAZ_BG_CHARBASE 0
#define LAZ_TILE_START 1
#define LAZ_PALETTE_SLOT 1
#define LAZ_TILEMAP_LAZ_ROW 9       // first tilemap row of the LAZ text (16px tall, 2 rows)
#define LAZ_TILEMAP_PRESENTS_ROW 11 // tilemap row with the presents text
#define LAZ_PRESENTS_DELAY 90       // frames between LAZ text and presents text (~1.5s)

// GBC screen (160x144) centered on the GBA screen (240x160)
#define LC_SCREEN_X 40
#define LC_SCREEN_Y 8
#define LC_BG_HOFS ((u16) - LC_SCREEN_X)
#define LC_BG_VOFS ((u16) - LC_SCREEN_Y)

// Panorama parallax bands (GBA scanlines)
#define LC_PANORAMA_TOP (LC_SCREEN_Y)
#define LC_PANORAMA_TREE_END (LC_SCREEN_Y + 0x5F)
#define LC_PANORAMA_BOTTOM (LC_SCREEN_Y + 144)

// BG0 layouts used by the Crystal intro scenes
#define LC_BGCNT_256 (BGCNT_PRIORITY(0) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(28) | BGCNT_16COLOR | BGCNT_TXT256x256)
#define LC_BGCNT_ALT (BGCNT_PRIORITY(0) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(29) | BGCNT_16COLOR | BGCNT_TXT256x256)
#define LC_BGCNT_512 (BGCNT_PRIORITY(0) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(28) | BGCNT_16COLOR | BGCNT_TXT512x256)

// Foreground grass strip (BG1) that hides the bottom of the pop-up sprites in the grass scene
#define LC_BGCNT_256_BEHIND (BGCNT_PRIORITY(1) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(28) | BGCNT_16COLOR | BGCNT_TXT256x256)
#define LC_BGCNT_GRASS_FG (BGCNT_PRIORITY(0) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(30) | BGCNT_16COLOR | BGCNT_TXT256x256)
#define LC_GRASS_FG_SCREENBASE 30
#define LC_GRASS_FG_BLANK_TILE 511 // unused char slot, cleared at load
#define LC_GRASS_FG_TILE_START 512 // unused char slots for the static grass1/2/3 tiles
#define LC_GRASS_FG_TOP_ROW 16    // strip sits over the sprites' bottoms (screen y 136-151)
#define LC_GRASS_FG_BACKDROP 0xC  // solid filler color in grass1/2/3, keyed out to transparent

// Speed lines (BG1) streaking down behind Suicune in the orange scenes. Crystal draws
// these as 20 single-tile OBJs (Crystal's "grass4") in a zigzag wave, behind the BG, moving 16px/frame and
// wrapping every 256px; a 256px-tall BG behind BG0 reproduces that exactly.
#define LC_BGCNT_SPEED_LINES (BGCNT_PRIORITY(1) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(30) | BGCNT_16COLOR | BGCNT_TXT256x256)
#define LC_SPEED_LINES_SCREENBASE 30
#define LC_SPEED_LINES_BLANK_TILE 511
#define LC_SPEED_LINES_TILE 512
#define LC_SPEED_LINES_PALETTE 8 // first BG palette not used by the GBC art
#define LC_SPEED_LINES_START_Y (LC_SCREEN_Y + 80) // Crystal spawns the wave at OAM y 96
#define LC_SPEED_LINES_SPEED 16
// The GBC art's orange (color 0) became color 1 in the converted tilesheets
#define LC_ART_ORANGE_INDEX 1
#define LC_SUICUNE_JUMP_NUM_TILES 144 // 128x72 tilesheet
#define LC_SUICUNE_BACK_NUM_TILES 272 // 128x136 tilesheet

// Suicune sprite states
enum
{
    LC_SUICUNE_IDLE,     // Runs in place
    LC_SUICUNE_RUN,      // Runs left across the screen
    LC_SUICUNE_RUN_SLOW, // Creeps left slowly
    LC_SUICUNE_DASH,     // Dashes off screen
};

COMMON_DATA u32 gIntroFrameCounter = 0;
COMMON_DATA struct GcmbStruct gMultibootProgramStruct = {0};

//==============================================================================
// Scene 1 data
//==============================================================================

static const u16 sIntroDittoGamefreakTilesheet_Pal[] = INCGFX_U16("graphics/intro/ditto_gamefreak_tilesheet.png", ".gbapal");
static const u16 sIntroLaz_Pal[] = INCGFX_U16("graphics/intro/laz.png", ".gbapal");
static const u32 sIntroLaz_Gfx[] = INCGFX_U32("graphics/intro/laz.png", ".4bpp.smol");
static const u16 sIntroLaz_Tilemap[] = INCBIN_U16("graphics/intro/laz.bin");

static const struct CompressedSpriteSheet sSpriteSheet_ditto_gamefreak_tilesheet[] =
    {
        {gIntroDittoGamefreakTilesheet_Gfx, 0x8000, TAG_DITTO_GAMEFREAK_TILESHEET},
        {},
};

static const struct SpritePalette sSpritePalette_DittoGamefreakTilesheet[] =
    {
        {sIntroDittoGamefreakTilesheet_Pal, TAG_DITTO_GAMEFREAK_TILESHEET},
        {},
};

static const struct OamData sOamData_DittoGamefreak =
    {
        .y = DISPLAY_HEIGHT,
        .affineMode = ST_OAM_AFFINE_OFF,
        .objMode = ST_OAM_OBJ_NORMAL,
        .mosaic = FALSE,
        .bpp = ST_OAM_4BPP,
        .shape = SPRITE_SHAPE(32x64),
        .x = 0,
        .matrixNum = 0,
        .size = SPRITE_SIZE(32x64),
        .tileNum = 0,
        .priority = 0,
        .paletteNum = 0,
        .affineParam = 0,
};

static const union AnimCmd sAnim_DittoGamefreak[] =
    {
        ANIMCMD_FRAME(0, 6),
        ANIMCMD_FRAME(32, 6),
        ANIMCMD_FRAME(64, 6),
        ANIMCMD_FRAME(96, 6),
        ANIMCMD_FRAME(128, 6),
        ANIMCMD_FRAME(160, 6),
        ANIMCMD_FRAME(192, 6),
        ANIMCMD_FRAME(224, 6),
        ANIMCMD_FRAME(256, 6),
        ANIMCMD_FRAME(288, 6),
        ANIMCMD_FRAME(320, 6),
        ANIMCMD_FRAME(352, 6),
        ANIMCMD_FRAME(384, 6),
        ANIMCMD_FRAME(416, 6),
        ANIMCMD_FRAME(448, 6),
        ANIMCMD_FRAME(480, 6),
        ANIMCMD_END,
};

static const union AnimCmd *const sAnims_DittoGamefreak[] =
    {
        sAnim_DittoGamefreak,
};

static const struct SpriteTemplate sSpriteTemplate_DittoGamefreak =
    {
        .tileTag = TAG_DITTO_GAMEFREAK_TILESHEET,
        .paletteTag = TAG_DITTO_GAMEFREAK_TILESHEET,
        .oam = &sOamData_DittoGamefreak,
        .anims = sAnims_DittoGamefreak,
        .callback = SpriteCB_DittoBounce,
};

//==============================================================================
// Main callbacks
//==============================================================================

static void VBlankCB_Intro(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
    ScanlineEffect_InitHBlankDmaTransfer();
}

void MainCB2_Intro(void)
{
    RunTasks();
    AnimateSprites();
    BuildOamBuffer();
    UpdatePaletteFade();
    if (gMain.newKeys != 0 && !gPaletteFade.active)
        SetMainCallback2(MainCB2_EndIntro);
    else if (gIntroFrameCounter != -1)
        gIntroFrameCounter++;
}

static void MainCB2_EndIntro(void)
{
    if (!UpdatePaletteFade())
        SetMainCallback2(CB2_InitTitleScreen);
}

//==============================================================================
// Scene 0: Copyright screen
//==============================================================================

static void LoadCopyrightGraphics(u16 tilesetAddress, u16 tilemapAddress, u16 paletteOffset)
{
    DecompressDataWithHeaderVram(gIntroCopyright_Gfx, (void *)(VRAM + tilesetAddress));
    DecompressDataWithHeaderVram(gIntroCopyright_Tilemap, (void *)(VRAM + tilemapAddress));
    LoadPalette(gIntroCopyright_Pal, paletteOffset, PLTT_SIZE_4BPP);
}

static void SerialCB_CopyrightScreen(void)
{
    GameCubeMultiBoot_HandleSerialInterrupt(&gMultibootProgramStruct);
}

static u8 SetUpCopyrightScreen(void)
{
    switch (gMain.state)
    {
    case COPYRIGHT_INITIALIZE:
        SetVBlankCallback(NULL);
        SetGpuReg(REG_OFFSET_BLDCNT, 0);
        SetGpuReg(REG_OFFSET_BLDALPHA, 0);
        SetGpuReg(REG_OFFSET_BLDY, 0);
        *(u16 *)PLTT = RGB_WHITE;
        SetGpuReg(REG_OFFSET_DISPCNT, 0);
        SetGpuReg(REG_OFFSET_BG0HOFS, 0);
        SetGpuReg(REG_OFFSET_BG0VOFS, 0);
        CpuFill32(0, (void *)VRAM, VRAM_SIZE);
        CpuFill32(0, (void *)OAM, OAM_SIZE);
        CpuFill16(0, (void *)(PLTT + 2), PLTT_SIZE - 2);
        ResetPaletteFade();
        LoadCopyrightGraphics(0, 0x3800, BG_PLTT_ID(0));
        ScanlineEffect_Stop();
        ResetTasks();
        ResetSpriteData();
        FreeAllSpritePalettes();
        BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_WHITEALPHA);
        SetGpuReg(REG_OFFSET_BG0CNT, BGCNT_PRIORITY(0) | BGCNT_CHARBASE(0) | BGCNT_SCREENBASE(7) | BGCNT_16COLOR | BGCNT_TXT256x256);
        EnableInterrupts(INTR_FLAG_VBLANK);
        SetVBlankCallback(VBlankCB_Intro);
        REG_DISPCNT = DISPCNT_MODE_0 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON;
        SetSerialCallback(SerialCB_CopyrightScreen);
        GameCubeMultiBoot_Init(&gMultibootProgramStruct);
    // REG_DISPCNT needs to be overwritten the second time, because otherwise the intro won't show up on VBA 1.7.2 and John GBA Lite emulators.
    // The REG_DISPCNT overwrite is NOT needed in m-GBA, No$GBA, VBA 1.8.0, My Boy and Pizza Boy GBA emulators.
        [[fallthrough]];
    case COPYRIGHT_EMULATOR_BLEND:
        REG_DISPCNT = DISPCNT_MODE_0 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON;
        [[fallthrough]];
    default:
        UpdatePaletteFade();
        gMain.state++;
        GameCubeMultiBoot_Main(&gMultibootProgramStruct);
        break;
    case COPYRIGHT_START_FADE:
        GameCubeMultiBoot_Main(&gMultibootProgramStruct);
        if (gMultibootProgramStruct.gcmb_field_2 != 1)
        {
            BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
            gMain.state++;
        }
        break;
    case COPYRIGHT_START_INTRO:
        if (UpdatePaletteFade())
            break;

        CreateTask(Task_Scene1_Load, 0);
        SetMainCallback2(MainCB2_Intro);

        if (gMultibootProgramStruct.gcmb_field_2 != 0)
        {
            if (gMultibootProgramStruct.gcmb_field_2 == 2)
            {
                // check the multiboot ROM header game code to see if we already did this
                if (*(u32 *)(EWRAM_START + 0xAC) == COLOSSEUM_GAME_CODE)
                {
                    CpuCopy16(&gMultiBootProgram_PokemonColosseum_Start, (void *)EWRAM_START, sizeof(gMultiBootProgram_PokemonColosseum_Start));
                    *(u32 *)(EWRAM_START + 0xAC) = COLOSSEUM_GAME_CODE;
                }
                GameCubeMultiBoot_ExecuteProgram(&gMultibootProgramStruct);
            }
        }
        else
        {
            GameCubeMultiBoot_Quit();
            SetSerialCallback(SerialCB);
        }
        return 0;
    }

    return 1;
}

void CB2_InitCopyrightScreenAfterBootup(void)
{
    if (!SetUpCopyrightScreen())
    {
        SetSaveBlocksPointers(GetSaveBlocksPointersBaseOffset());
        ResetMenuAndMonGlobals();
        Save_ResetSaveCounters();
        LoadGameSave(SAVE_NORMAL);
        if (gSaveFileStatus == SAVE_STATUS_EMPTY || gSaveFileStatus == SAVE_STATUS_CORRUPT)
            Sav2_ClearSetDefault();
        SetPokemonCryStereo(gSaveBlock2Ptr->optionsSound);
        InitHeap(gHeap, HEAP_SIZE);
    }
}

void CB2_InitCopyrightScreenAfterTitleScreen(void)
{
    SetUpCopyrightScreen();
}

//==============================================================================
// Scene 1: Ditto/Game Freak logo, LAZ presents
//==============================================================================

static void ShowLazText(void)
{
    DmaClear16(3, (void *)BG_CHAR_ADDR(LAZ_BG_CHARBASE), 0x20);
    DecompressDataWithHeaderVram(sIntroLaz_Gfx, (void *)(BG_CHAR_ADDR(LAZ_BG_CHARBASE) + LAZ_TILE_START * 0x20));
    // Only show the two LAZ text rows for now; the presents row is copied in later by ShowPresentsText
    DmaClear16(3, (void *)BG_SCREEN_ADDR(LAZ_BG_SCREENBASE), BG_SCREEN_SIZE);
    DmaCopy16(3, &sIntroLaz_Tilemap[LAZ_TILEMAP_LAZ_ROW * 32], (void *)(BG_SCREEN_ADDR(LAZ_BG_SCREENBASE) + LAZ_TILEMAP_LAZ_ROW * 64), 2 * 64);
    LoadPalette(sIntroLaz_Pal, BG_PLTT_ID(LAZ_PALETTE_SLOT), sizeof(sIntroLaz_Pal));

    SetGpuReg(REG_OFFSET_BG0CNT, BGCNT_PRIORITY(1) | BGCNT_CHARBASE(LAZ_BG_CHARBASE) | BGCNT_SCREENBASE(LAZ_BG_SCREENBASE) | BGCNT_16COLOR | BGCNT_TXT256x256);
    SetGpuRegBits(REG_OFFSET_DISPCNT, DISPCNT_BG0_ON);
}

static void ShowPresentsText(void)
{
    DmaCopy16(3, &sIntroLaz_Tilemap[LAZ_TILEMAP_PRESENTS_ROW * 32], (void *)(BG_SCREEN_ADDR(LAZ_BG_SCREENBASE) + LAZ_TILEMAP_PRESENTS_ROW * 64), 64);
}

#define tDittoSpriteId data[0]
#define tLazShown data[1]
#define tPresentsShown data[2]
#define tPresentsTimer data[3]
#define tTransformStarted data[4]
#define tTransformTimer data[5]

#define sJumpHeight data[1]
#define sSineIdx data[2]

// Port of Crystal's GameFreakLogo_Bounce: the y offset follows the negative
// half of a sine wave, halving the bounce height each time it hits the ground
static void SpriteCB_DittoBounce(struct Sprite *sprite)
{
    if (sprite->sJumpHeight != 0)
    {
        u8 idx = sprite->sSineIdx;
        u8 offset = idx;

        // Keep the offset in the negative part of the wave so the ditto stays above the ground
        if (offset < 128)
            offset += 128;
        sprite->y2 = Sin(offset, sprite->sJumpHeight);
        sprite->sSineIdx -= 4; // 1/64th of a circle per frame, as on GBC
        // If the ditto's reached the ground, decrement the jump height and play the sfx
        if ((idx & 0x7F) == 0)
        {
            sprite->sJumpHeight -= DITTO_BOUNCE_DECREMENT;
            PlaySE(SE_DITTOBOUNCE);
        }
    }
    else
    {
        sprite->y2 = 0;
        SeekSpriteAnim(sprite, DITTO_ANIM_FRAME_DITTO); // rest on the ditto frame (stays paused)
        sprite->callback = SpriteCallbackDummy;
    }
}

void Task_Scene1_Load(u8 taskId)
{
    SetVBlankCallback(NULL);
    IntroResetGpuRegs();

    LoadCompressedSpriteSheet(sSpriteSheet_ditto_gamefreak_tilesheet);
    LoadSpritePalettes(sSpritePalette_DittoGamefreakTilesheet);

    gTasks[taskId].func = Task_Scene1_DittoLogo;
}

static void Task_Scene1_DittoLogo(u8 taskId)
{
    // BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
    // Clear the stale copyright-screen colors out of BG palette 0 so the
    // fade out of this scene starts from the black backdrop instead of
    // popping back to the copyright screen's gray background
    CpuFill16(RGB_BLACK, &gPlttBufferUnfaded[BG_PLTT_ID(0)], PLTT_SIZE_4BPP);
    CpuFill16(RGB_BLACK, &gPlttBufferFaded[BG_PLTT_ID(0)], PLTT_SIZE_4BPP);
    SetVBlankCallback(VBlankCB_Intro);
    SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_MODE_0 | DISPCNT_OBJ_1D_MAP | DISPCNT_OBJ_ON);
    gTasks[taskId].tDittoSpriteId = CreateSprite(&sSpriteTemplate_DittoGamefreak, DISPLAY_WIDTH / 2, DITTO_FALL_END_Y, 0);
    gSprites[gTasks[taskId].tDittoSpriteId].sJumpHeight = DITTO_BOUNCE_HEIGHT;
    gSprites[gTasks[taskId].tDittoSpriteId].sSineIdx = DITTO_BOUNCE_SINE_START;
    gSprites[gTasks[taskId].tDittoSpriteId].animPaused = TRUE; // hold the ditto frame until the transform starts
    gTasks[taskId].tLazShown = FALSE;
    gTasks[taskId].tPresentsShown = FALSE;
    gTasks[taskId].tPresentsTimer = 0;
    gTasks[taskId].tTransformStarted = FALSE;
    gTasks[taskId].tTransformTimer = 0;
    gTasks[taskId].func = Task_Scene1_DittoAnimation;
    gIntroFrameCounter = 0;
    ResetSerial();
}

static void Task_Scene1_DittoAnimation(u8 taskId)
{
    // Once the bounce has settled, wait a moment before playing the transform anim
    if (!gTasks[taskId].tTransformStarted && gSprites[gTasks[taskId].tDittoSpriteId].callback == SpriteCallbackDummy
        && ++gTasks[taskId].tTransformTimer > DITTO_TRANSFORM_DELAY)
    {
        gSprites[gTasks[taskId].tDittoSpriteId].animPaused = FALSE;
        PlaySE(SE_DITTOTRANSFORM);
        gTasks[taskId].tTransformStarted = TRUE;
    }

    if (!gTasks[taskId].tLazShown && gSprites[gTasks[taskId].tDittoSpriteId].animEnded)
    {
        ShowLazText();
        PlaySE(SE_GAMEFREAKPRESENTS);
        gTasks[taskId].tLazShown = TRUE;
    }

    if (gTasks[taskId].tLazShown && !gTasks[taskId].tPresentsShown && ++gTasks[taskId].tPresentsTimer > LAZ_PRESENTS_DELAY)
    {
        ShowPresentsText();
        gTasks[taskId].tPresentsShown = TRUE;
    }

    if (gIntroFrameCounter > TIMER_LC_LOGO_END)
    {
        // Fade out the logo and start the Crystal intro cinematic
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
        gTasks[taskId].func = Task_Scene1_End;
    }
}

static void Task_Scene1_End(u8 taskId)
{
    if (!gPaletteFade.active)
        gTasks[taskId].func = Task_CrystalScene_UnownA_Load;
}

#undef tDittoSpriteId
#undef tLazShown
#undef tPresentsShown
#undef tPresentsTimer
#undef tTransformStarted
#undef tTransformTimer
#undef sJumpHeight
#undef sSineIdx

//==============================================================================
// Scene 2: Crystal intro (GBC port) data
//==============================================================================

// BG scene data
static const u32 sLC_UnownsTiles[] = INCGFX_U32("graphics/intro/crystal/unowns_tiles.png", ".4bpp.smol");
static const u32 sLC_UnownAMap[] = INCGFX_U32("graphics/intro/crystal/unown_a_map.bin", ".smolTM");
static const u32 sLC_UnownHIMap[] = INCGFX_U32("graphics/intro/crystal/unown_hi_map.bin", ".smolTM");
static const u32 sLC_UnownsMap[] = INCGFX_U32("graphics/intro/crystal/unowns_map.bin", ".smolTM");
static const u32 sLC_BackgroundTiles[] = INCGFX_U32("graphics/intro/crystal/background_tiles.png", ".4bpp.smol");
static const u32 sLC_BackgroundMap[] = INCGFX_U32("graphics/intro/crystal/background_map.bin", ".smolTM");
static const u16 sLC_BackgroundPal[] = INCGFX_U16("graphics/intro/crystal/background.pal", ".gbapal");
static const u32 sLC_Grass1Gfx[] = INCGFX_U32("graphics/intro/crystal/grass1.png", ".4bpp");
static const u32 sLC_Grass2Gfx[] = INCGFX_U32("graphics/intro/crystal/grass2.png", ".4bpp");
static const u32 sLC_Grass3Gfx[] = INCGFX_U32("graphics/intro/crystal/grass3.png", ".4bpp");
static const u32 sLC_SpeedLineGfx[] = INCGFX_U32("graphics/intro/crystal/speed_line.png", ".4bpp");
static const u16 sLC_SpeedLinePal[] = INCGFX_U16("graphics/intro/crystal/speed_line.png", ".gbapal");
static const u32 sLC_SuicuneJumpTiles[] = INCGFX_U32("graphics/intro/crystal/suicune_jump_tiles.png", ".4bpp.smol");
static const u32 sLC_SuicuneJumpMap[] = INCGFX_U32("graphics/intro/crystal/suicune_jump_map.bin", ".smolTM");
static const u32 sLC_SuicuneJumpMap2[] = INCGFX_U32("graphics/intro/crystal/suicune_jump_map2.bin", ".smolTM");
static const u16 sLC_SuicunePal[] = INCGFX_U16("graphics/intro/crystal/suicune.pal", ".gbapal");
static const u32 sLC_SuicuneCloseTiles[] = INCGFX_U32("graphics/intro/crystal/suicune_close_tiles.png", ".4bpp.smol");
static const u32 sLC_SuicuneCloseMap[] = INCGFX_U32("graphics/intro/crystal/suicune_close_map.bin", ".smolTM");
static const u16 sLC_SuicuneClosePal[] = INCGFX_U16("graphics/intro/crystal/suicune_close.pal", ".gbapal");
static const u32 sLC_SuicuneBackTiles[] = INCGFX_U32("graphics/intro/crystal/suicune_back_tiles.png", ".4bpp.smol");
static const u32 sLC_SuicuneBackMap[] = INCGFX_U32("graphics/intro/crystal/suicune_back_map.bin", ".smolTM");
static const u32 sLC_SuicuneBackMap2[] = INCGFX_U32("graphics/intro/crystal/suicune_back_map2.bin", ".smolTM");

// Sprite data
static const u32 sLC_SuicuneRunGfx[] = INCGFX_U32("graphics/intro/crystal/suicune_run.png", ".4bpp.smol");
static const u16 sLC_SuicuneRunPal[] = INCGFX_U16("graphics/intro/crystal/suicune_run.png", ".gbapal");
static const u32 sLC_PichuGfx[] = INCGFX_U32("graphics/intro/crystal/pichu.png", ".4bpp.smol");
static const u16 sLC_PichuPal[] = INCGFX_U16("graphics/intro/crystal/pichu.png", ".gbapal");
static const u32 sLC_WooperGfx[] = INCGFX_U32("graphics/intro/crystal/wooper.png", ".4bpp.smol");
static const u16 sLC_WooperPal[] = INCGFX_U16("graphics/intro/crystal/wooper.png", ".gbapal");
static const u32 sLC_UnownBackGfx[] = INCGFX_U32("graphics/intro/crystal/unown_back.png", ".4bpp.smol");
static const u16 sLC_UnownBackPal[] = INCGFX_U16("graphics/intro/crystal/unown_back.png", ".gbapal");
static const u32 sLC_PulseGfx[] = INCGFX_U32("graphics/intro/crystal/pulse.png", ".4bpp.smol");
static const u16 sLC_PulsePal[] = INCGFX_U16("graphics/intro/crystal/pulse.png", ".gbapal");

static const struct CompressedSpriteSheet sLC_SpriteSheet_Suicune = {sLC_SuicuneRunGfx, 0x2000, TAG_LC_SUICUNE};
static const struct CompressedSpriteSheet sLC_SpriteSheet_Pichu = {sLC_PichuGfx, 0x1800, TAG_LC_PICHU};
static const struct CompressedSpriteSheet sLC_SpriteSheet_Wooper = {sLC_WooperGfx, 0x200, TAG_LC_WOOPER};
static const struct CompressedSpriteSheet sLC_SpriteSheet_UnownBack = {sLC_UnownBackGfx, 0x1400, TAG_LC_UNOWN}; // 5 frames of 32x64
static const struct CompressedSpriteSheet sLC_SpriteSheet_Pulse = {sLC_PulseGfx, 0x3800, TAG_LC_PULSE};

static const struct SpritePalette sLC_SpritePalette_Suicune = {sLC_SuicuneRunPal, TAG_LC_SUICUNE};
static const struct SpritePalette sLC_SpritePalette_Pichu = {sLC_PichuPal, TAG_LC_PICHU};
static const struct SpritePalette sLC_SpritePalette_Wooper = {sLC_WooperPal, TAG_LC_WOOPER};
static const struct SpritePalette sLC_SpritePalette_UnownBack = {sLC_UnownBackPal, TAG_LC_UNOWN};
static const struct SpritePalette sLC_SpritePalette_Pulse = {sLC_PulsePal, TAG_LC_PULSE};

static const struct OamData sLC_OamData_64x64 =
    {
        .y = DISPLAY_HEIGHT,
        .affineMode = ST_OAM_AFFINE_OFF,
        .objMode = ST_OAM_OBJ_NORMAL,
        .bpp = ST_OAM_4BPP,
        .shape = SPRITE_SHAPE(64x64),
        .size = SPRITE_SIZE(64x64),
        .priority = 0,
};
static const struct OamData sLC_OamData_32x32 =
    {
        .y = DISPLAY_HEIGHT,
        .affineMode = ST_OAM_AFFINE_OFF,
        .objMode = ST_OAM_OBJ_NORMAL,
        .bpp = ST_OAM_4BPP,
        .shape = SPRITE_SHAPE(32x32),
        .size = SPRITE_SIZE(32x32),
        .priority = 0,
};
static const struct OamData sLC_OamData_32x64 =
    {
        .y = DISPLAY_HEIGHT,
        .affineMode = ST_OAM_AFFINE_OFF,
        .objMode = ST_OAM_OBJ_NORMAL,
        .bpp = ST_OAM_4BPP,
        .shape = SPRITE_SHAPE(32x64),
        .size = SPRITE_SIZE(32x64),
        .priority = 0,
};

static const union AnimCmd sLC_Anim_SuicuneRun[] =
    {
        ANIMCMD_FRAME(0, 4),
        ANIMCMD_FRAME(64, 4),
        ANIMCMD_FRAME(128, 4),
        ANIMCMD_FRAME(192, 4),
        ANIMCMD_JUMP(0),
};
static const union AnimCmd *const sLC_Anims_Suicune[] = {sLC_Anim_SuicuneRun};

static const union AnimCmd sLC_Anim_Pichu[] =
    {
        ANIMCMD_FRAME(0, 24),
        ANIMCMD_FRAME(64, 6),
        ANIMCMD_FRAME(128, 6),
        ANIMCMD_END,
};
static const union AnimCmd *const sLC_Anims_Pichu[] = {sLC_Anim_Pichu};

static const union AnimCmd sLC_Anim_SingleFrame32[] =
    {
        ANIMCMD_FRAME(0, 8),
        ANIMCMD_END,
};
static const union AnimCmd *const sLC_Anims_SingleFrame32[] = {sLC_Anim_SingleFrame32};

static const union AnimCmd sLC_Anim_UnownBack[] =
    {
        ANIMCMD_FRAME(0, 3),
        ANIMCMD_FRAME(32, 3),
        ANIMCMD_FRAME(64, 3),
        ANIMCMD_FRAME(96, 7),
        ANIMCMD_FRAME(128, 7),
        ANIMCMD_END,
};
static const union AnimCmd *const sLC_Anims_UnownBack[] = {sLC_Anim_UnownBack};

// One anim per pulse ring radius (7 frames of 64x64 = 64 tiles each)
#define LC_PULSE_FRAME(n)                            \
    static const union AnimCmd sLC_Anim_Pulse##n[] = \
        {                                            \
            ANIMCMD_FRAME((n) * 64, 8),              \
            ANIMCMD_END,                             \
    }
LC_PULSE_FRAME(0);
LC_PULSE_FRAME(1);
LC_PULSE_FRAME(2);
LC_PULSE_FRAME(3);
LC_PULSE_FRAME(4);
LC_PULSE_FRAME(5);
LC_PULSE_FRAME(6);
static const union AnimCmd *const sLC_Anims_Pulse[] =
    {
        sLC_Anim_Pulse0,
        sLC_Anim_Pulse1,
        sLC_Anim_Pulse2,
        sLC_Anim_Pulse3,
        sLC_Anim_Pulse4,
        sLC_Anim_Pulse5,
        sLC_Anim_Pulse6,
};

static const struct SpriteTemplate sLC_SpriteTemplate_Suicune =
    {
        .tileTag = TAG_LC_SUICUNE,
        .paletteTag = TAG_LC_SUICUNE,
        .oam = &sLC_OamData_64x64,
        .anims = sLC_Anims_Suicune,
        .callback = SpriteCB_CrystalSuicune,
};
static const struct SpriteTemplate sLC_SpriteTemplate_Pichu =
    {
        .tileTag = TAG_LC_PICHU,
        .paletteTag = TAG_LC_PICHU,
        .oam = &sLC_OamData_64x64,
        .anims = sLC_Anims_Pichu,
        .callback = SpriteCB_CrystalHop,
};
static const struct SpriteTemplate sLC_SpriteTemplate_Wooper =
    {
        .tileTag = TAG_LC_WOOPER,
        .paletteTag = TAG_LC_WOOPER,
        .oam = &sLC_OamData_32x32,
        .anims = sLC_Anims_SingleFrame32,
        .callback = SpriteCB_CrystalHop,
};
static const struct SpriteTemplate sLC_SpriteTemplate_UnownBack =
    {
        .tileTag = TAG_LC_UNOWN,
        .paletteTag = TAG_LC_UNOWN,
        .oam = &sLC_OamData_32x64,
        .anims = sLC_Anims_UnownBack,
        .callback = SpriteCB_CrystalUnownBack,
};
static const struct SpriteTemplate sLC_SpriteTemplate_Pulse =
    {
        .tileTag = TAG_LC_PULSE,
        .paletteTag = TAG_LC_PULSE,
        .oam = &sLC_OamData_64x64,
        .anims = sLC_Anims_Pulse,
        .callback = SpriteCB_CrystalPulse,
};

static const u16 sLC_AppearUnownColors[4] =
    {
        RGB(24, 12, 9),
        RGB(31, 31, 31),
        RGB(12, 0, 31),
        RGB(0, 0, 0),
};

//==============================================================================
// Scene 2: Crystal intro (GBC port)
//==============================================================================

// Task data
#define tTimer data[1]
#define tTreeX data[2]
#define tGrassX data[3]
#define tSpriteId data[4]
#define tScroll data[5]
#define tMapFrame data[6]
#define tSpeedLinesY data[7]

//--------------------------------------------------------------- BG helpers

static void CrystalIntro_InitBg(u16 bgCnt)
{
    SetGpuReg(REG_OFFSET_BG0CNT, bgCnt);
    SetGpuReg(REG_OFFSET_BG0HOFS, LC_BG_HOFS);
    SetGpuReg(REG_OFFSET_BG0VOFS, LC_BG_VOFS);
    SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_MODE_0 | DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_OBJ_ON);
}

static void CrystalIntro_LoadBg(const u32 *tiles, const u32 *map)
{
    DecompressDataWithHeaderVram(tiles, (void *)BG_CHAR_ADDR(0));
    DecompressDataWithHeaderVram(map, (void *)BG_SCREEN_ADDR(28));
}

// Set all 8 BG palettes used by the Unown scenes to black
static void CrystalIntro_BlackenBgPals(void)
{
    CpuFill16(RGB_BLACK, &gPlttBufferUnfaded[BG_PLTT_ID(0)], 8 * PLTT_SIZE_4BPP);
    CpuFill16(RGB_BLACK, &gPlttBufferFaded[BG_PLTT_ID(0)], 8 * PLTT_SIZE_4BPP);
}

static void CrystalIntro_UnownFadePal(u8 palNum, u8 val)
{
    u8 v = val & 63;

    if (v > 31)
        v = 63 - v;
    CrystalIntro_BlackenBgPals();
    gPlttBufferFaded[BG_PLTT_ID(palNum) + 2] = RGB(v, v, v);
    gPlttBufferFaded[BG_PLTT_ID(palNum) + 3] = RGB(0, v / 2, v);
    gPlttBufferFaded[BG_PLTT_ID(palNum) + 4] = RGB(0, 0, v);
}

static void CrystalIntro_UpdatePanoramaScroll(u16 treeX, u16 grassX)
{
    int i;

    for (i = 0; i < DISPLAY_HEIGHT; i++)
    {
        u16 x = 0;
        if (i >= LC_PANORAMA_TOP && i < LC_PANORAMA_TREE_END)
            x = treeX;
        else if (i >= LC_PANORAMA_TREE_END && i < LC_PANORAMA_BOTTOM)
            x = grassX;
        gScanlineEffectRegBuffers[0][i] = x;
        gScanlineEffectRegBuffers[1][i] = x;
    }
}

static void CrystalIntro_StartPanoramaScanlineEffect(void)
{
    struct ScanlineEffectParams params;

    ScanlineEffect_Clear();
    params.dmaDest = &REG_BG0HOFS;
    params.dmaControl = SCANLINE_EFFECT_DMACNT_16BIT;
    params.initState = 1;
    params.unused9 = 0;
    ScanlineEffect_SetParams(params);
}

static void CrystalIntro_LoadPanorama(u8 taskId)
{
    CrystalIntro_LoadBg(sLC_BackgroundTiles, sLC_BackgroundMap);
    LoadPalette(sLC_BackgroundPal, BG_PLTT_ID(0), sizeof(sLC_BackgroundPal));
    CrystalIntro_InitBg(LC_BGCNT_256);
    SetGpuReg(REG_OFFSET_BG0HOFS, 0); // panorama wraps, use the full GBA width
    CrystalIntro_UpdatePanoramaScroll(gTasks[taskId].tTreeX, gTasks[taskId].tGrassX);
    CrystalIntro_StartPanoramaScanlineEffect();
}

// Foreground grass strip on BG1.
static void CrystalIntro_CreateGrassFgStrip(u8 taskId)
{
    static const u32 *const grassGfx[3] = {sLC_Grass1Gfx, sLC_Grass2Gfx, sLC_Grass3Gfx};
    u16 *fgMap = (u16 *)BG_SCREEN_ADDR(LC_GRASS_FG_SCREENBASE);
    u32 buf[4 * TILE_SIZE_4BPP / 4];
    u32 f, i, n, col;

    for (f = 0; f < 3; f++)
    {
        for (i = 0; i < ARRAY_COUNT(buf); i++)
        {
            u32 v = grassGfx[f][i];
            u32 out = 0;
            for (n = 0; n < 32; n += 4)
            {
                u32 nib = (v >> n) & 0xF;
                if (nib != LC_GRASS_FG_BACKDROP)
                    out |= nib << n;
            }
            buf[i] = out;
        }
        CpuCopy16(buf, (void *)(BG_CHAR_ADDR(0) + (LC_GRASS_FG_TILE_START + f * 4) * TILE_SIZE_4BPP), 4 * TILE_SIZE_4BPP);
    }
    DmaFill16(3, 0, (void *)(BG_CHAR_ADDR(0) + LC_GRASS_FG_BLANK_TILE * TILE_SIZE_4BPP), TILE_SIZE_4BPP);
    DmaFill16(3, LC_GRASS_FG_BLANK_TILE, (void *)BG_SCREEN_ADDR(LC_GRASS_FG_SCREENBASE), BG_SCREEN_SIZE);
    for (col = 0; col < 32; col += 2)
    {
        u16 base = LC_GRASS_FG_TILE_START + ((col >> 1) % 3) * 4; // alternate grass1/2/3 across the row
        fgMap[LC_GRASS_FG_TOP_ROW * 32 + col] = base;
        fgMap[LC_GRASS_FG_TOP_ROW * 32 + col + 1] = base + 1;
        fgMap[(LC_GRASS_FG_TOP_ROW + 1) * 32 + col] = base + 2;
        fgMap[(LC_GRASS_FG_TOP_ROW + 1) * 32 + col + 1] = base + 3;
    }
    SetGpuReg(REG_OFFSET_BG0CNT, LC_BGCNT_256_BEHIND); // sprites go between BG0 and BG1
    SetGpuReg(REG_OFFSET_BG1CNT, LC_BGCNT_GRASS_FG);
    SetGpuReg(REG_OFFSET_BG1HOFS, gTasks[taskId].tGrassX); // scrolls with the grass band
    SetGpuReg(REG_OFFSET_BG1VOFS, LC_BG_VOFS);
    SetGpuRegBits(REG_OFFSET_DISPCNT, DISPCNT_BG1_ON);
}

// Key out the art's orange so BG1 behind it shows through, as the GBC's
// behind-BG OBJs did over BG color 0. The backdrop is set to orange instead.
static void CrystalIntro_MakeOrangeTransparent(u32 numTiles)
{
    u32 *tiles = (u32 *)BG_CHAR_ADDR(0);
    u32 i, n;

    for (i = 0; i < numTiles * (TILE_SIZE_4BPP / 4); i++)
    {
        u32 v = tiles[i];
        u32 out = 0;
        for (n = 0; n < 32; n += 4)
        {
            u32 nib = (v >> n) & 0xF;
            if (nib != LC_ART_ORANGE_INDEX)
                out |= nib << n;
        }
        tiles[i] = out;
    }
}

// Speed lines on BG1, behind BG0. One zigzag wave of speed line tiles across the map.
static void CrystalIntro_CreateSpeedLines(u8 taskId)
{
    // Column heights of Crystal's IntroSuicuneAway OAM set, starting at GBC x = 8
    static const u8 rowOffsets[8] = {0, 1, 2, 3, 4, 3, 2, 1};
    u16 *map = (u16 *)BG_SCREEN_ADDR(LC_SPEED_LINES_SCREENBASE);
    u32 col;

    LoadPalette(sLC_SpeedLinePal, BG_PLTT_ID(LC_SPEED_LINES_PALETTE), sizeof(sLC_SpeedLinePal));
    DmaCopy16(3, sLC_SpeedLineGfx, (void *)(BG_CHAR_ADDR(0) + LC_SPEED_LINES_TILE * TILE_SIZE_4BPP), TILE_SIZE_4BPP);
    DmaFill16(3, 0, (void *)(BG_CHAR_ADDR(0) + LC_SPEED_LINES_BLANK_TILE * TILE_SIZE_4BPP), TILE_SIZE_4BPP);
    DmaFill16(3, LC_SPEED_LINES_BLANK_TILE, map, BG_SCREEN_SIZE);
    for (col = 0; col < 32; col++)
        map[rowOffsets[(col - 1) & 7] * 32 + col] = LC_SPEED_LINES_TILE | (LC_SPEED_LINES_PALETTE << 12);
    gTasks[taskId].tSpeedLinesY = -LC_SPEED_LINES_START_Y;
    SetGpuReg(REG_OFFSET_BG1CNT, LC_BGCNT_SPEED_LINES);
    SetGpuReg(REG_OFFSET_BG1HOFS, LC_BG_HOFS);
    SetGpuReg(REG_OFFSET_BG1VOFS, gTasks[taskId].tSpeedLinesY);
    SetGpuRegBits(REG_OFFSET_DISPCNT, DISPCNT_BG1_ON);
}

static void CrystalIntro_ScrollSpeedLines(u8 taskId)
{
    gTasks[taskId].tSpeedLinesY -= LC_SPEED_LINES_SPEED;
    SetGpuReg(REG_OFFSET_BG1VOFS, gTasks[taskId].tSpeedLinesY);
}

//------------------------------------------------------------------ sprites

#define sTimer data[1]
#define sMatrix data[2]
#define sRadius data[3]
#define sDelay data[4]
#define sHopHeight data[5]

// Pichu's artwork is cut off below the grass strip, so it must stay lower
#define LC_HOP_HEIGHT_WOOPER 12
#define LC_HOP_HEIGHT_PICHU 6

#define LC_PULSE_MAX_DRAWN_RADIUS 28
#define LC_PULSE_MAX_RADIUS 56

static void SpriteCB_CrystalPulse(struct Sprite *sprite)
{
    if (sprite->sDelay != 0)
    {
        sprite->sDelay--;
        return;
    }
    if (sprite->sRadius == 0)
    {
        sprite->invisible = FALSE;
        sprite->oam.affineMode = ST_OAM_AFFINE_DOUBLE;
        sprite->oam.matrixNum = sprite->sMatrix;
        CalcCenterToCornerVec(sprite, SPRITE_SHAPE(64x64), SPRITE_SIZE(64x64), ST_OAM_AFFINE_DOUBLE);
        SetOamMatrix(sprite->sMatrix, 256, 0, 0, 256);
        sprite->sRadius = 4;
        return;
    }
    sprite->sRadius += 2;
    if (sprite->sRadius > LC_PULSE_MAX_RADIUS)
    {
        DestroySprite(sprite);
        return;
    }
    if (sprite->sRadius <= LC_PULSE_MAX_DRAWN_RADIUS)
    {
        if (((sprite->sRadius - 4) & 3) == 0)
            StartSpriteAnim(sprite, (sprite->sRadius - 4) / 4);
    }
    else
    {
        // 256 * LC_PULSE_MAX_DRAWN_RADIUS / radius
        u16 scale = 7168 / sprite->sRadius;
        SetOamMatrix(sprite->sMatrix, scale, 0, 0, scale);
    }
}

static void CrystalIntro_CreatePulse(s16 x, s16 y)
{
    u8 spriteId = CreateSprite(&sLC_SpriteTemplate_Pulse, x, y, 2);

    if (spriteId != MAX_SPRITES)
    {
        gSprites[spriteId].invisible = TRUE;
        gSprites[spriteId].sMatrix = 8;
    }
}

static void SpriteCB_CrystalSuicune(struct Sprite *sprite)
{
    switch (sprite->sState)
    {
    case LC_SUICUNE_IDLE:
        break;
    case LC_SUICUNE_RUN:
    case LC_SUICUNE_DASH:
        sprite->x -= 8;
        break;
    case LC_SUICUNE_RUN_SLOW:
        sprite->x -= 2;
        break;
    }
    if ((sprite->sState == LC_SUICUNE_DASH && sprite->x < 0)
     || (sprite->sState == LC_SUICUNE_RUN && sprite->x < -64))
        DestroySprite(sprite);
}

// Single hop out of the grass for Pichu/Wooper
static void SpriteCB_CrystalHop(struct Sprite *sprite)
{
    if (sprite->sTimer < 128)
    {
        sprite->sTimer += 3;
        if (sprite->sTimer > 128)
            sprite->sTimer = 128;
        sprite->y2 = -Sin(sprite->sTimer, sprite->sHopHeight);
    }
    else
    {
        sprite->y2 = 0;
        sprite->callback = SpriteCallbackDummy;
    }
}

// The original intro holds this Unown offscreen until scene frame 0x40.
static void SpriteCB_CrystalUnownBack(struct Sprite *sprite)
{
    sprite->invisible = TRUE;
    sprite->animPaused = TRUE;
    if (++sprite->sTimer > 0x40)
    {
        sprite->invisible = FALSE;
        sprite->animPaused = FALSE;
        sprite->callback = SpriteCallbackDummy;
    }
}

//------------------------------------------------- scene: Unown A fades in

static void Task_CrystalScene_UnownA_Load(u8 taskId)
{
    ResetSpriteData();
    FreeAllSpritePalettes();
    LoadCompressedSpriteSheet(&sLC_SpriteSheet_Pulse);
    LoadSpritePalette(&sLC_SpritePalette_Pulse);
    CrystalIntro_BlackenBgPals();
    CrystalIntro_LoadBg(sLC_UnownsTiles, sLC_UnownAMap);
    CrystalIntro_InitBg(LC_BGCNT_256);
    gTasks[taskId].tTimer = 0;
    gTasks[taskId].func = Task_CrystalScene_UnownA;
}

// Frames of black screen before the first Unown starts fading in
#define LC_UNOWN_A_START_DELAY 48

static void Task_CrystalScene_UnownA(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    if (tTimer >= LC_UNOWN_A_START_DELAY + 0x80)
    {
        gTasks[taskId].func = Task_CrystalScene_Panorama1_Load;
        return;
    }
    if (tTimer == LC_UNOWN_A_START_DELAY + 0x60)
    {
        CrystalIntro_CreatePulse(LC_SCREEN_X + 80, LC_SCREEN_Y + 72); // on the Unown's eye
        PlaySE(SE_INTROUNOWN1);
    }
    if (tTimer >= LC_UNOWN_A_START_DELAY)
        CrystalIntro_UnownFadePal(0, tTimer - LC_UNOWN_A_START_DELAY);
    tTimer++;
}

//------------------------------------------------- scene: scrolling panorama

static void Task_CrystalScene_Panorama1_Load(u8 taskId)
{
    ResetSpriteData();
    FreeAllSpritePalettes();
    gTasks[taskId].tTreeX = 0;
    gTasks[taskId].tGrassX = 0;
    CrystalIntro_LoadPanorama(taskId);
    CrystalIntro_CreateGrassFgStrip(taskId);
    // Fade in from the black gap between scenes
    BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
    gTasks[taskId].tTimer = 0;
    gTasks[taskId].func = Task_CrystalScene_Panorama1;
}

static void Task_CrystalScene_Panorama1(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    // Fade out to black before the next Unown scene
    if (tTimer == 0x80 - 32)
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
    if (tTimer >= 0x80)
    {
        if (!gPaletteFade.active)
        {
            ScanlineEffect_Stop();
            gTasks[taskId].func = Task_CrystalScene_UnownHI_Load;
        }
        return;
    }
    if (tTimer & 1)
        tTreeX++;
    tGrassX += 2;
    CrystalIntro_UpdatePanoramaScroll(tTreeX, tGrassX);
    SetGpuReg(REG_OFFSET_BG1HOFS, tGrassX); // grass strip scrolls with the band
    tTimer++;
}

//------------------------------------------------- scene: Unowns H and I

static void Task_CrystalScene_UnownHI_Load(u8 taskId)
{
    ResetSpriteData();
    FreeAllSpritePalettes();
    LoadCompressedSpriteSheet(&sLC_SpriteSheet_Pulse);
    LoadSpritePalette(&sLC_SpritePalette_Pulse);
    CrystalIntro_BlackenBgPals();
    CrystalIntro_LoadBg(sLC_UnownsTiles, sLC_UnownHIMap);
    CrystalIntro_InitBg(LC_BGCNT_256);
    gTasks[taskId].tTimer = 0;
    gTasks[taskId].func = Task_CrystalScene_UnownHI;
}

static void Task_CrystalScene_UnownHI(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    if (tTimer >= 0x80)
    {
        gTasks[taskId].func = Task_CrystalScene_SuicuneRun_Load;
        return;
    }
    if (tTimer == 0x20)
    {
        CrystalIntro_CreatePulse(LC_SCREEN_X + 112, LC_SCREEN_Y + 40);
        PlaySE(SE_INTROUNOWN2);
    }
    if (tTimer == 0x60)
    {
        CrystalIntro_CreatePulse(LC_SCREEN_X + 40, LC_SCREEN_Y + 96);
        PlaySE(SE_INTROUNOWN1);
    }
    if (tTimer < 0x40)
        CrystalIntro_UnownFadePal(0, tTimer);
    else
        CrystalIntro_UnownFadePal(1, tTimer);
    tTimer++;
}

//------------------------------------------------- scene: Suicune runs past

static void Task_CrystalScene_SuicuneRun_Load(u8 taskId)
{
    ResetSpriteData();
    FreeAllSpritePalettes();
    LoadCompressedSpriteSheet(&sLC_SpriteSheet_Suicune);
    LoadSpritePalette(&sLC_SpritePalette_Suicune);
    LoadCompressedSpriteSheet(&sLC_SpriteSheet_Pichu);
    LoadSpritePalette(&sLC_SpritePalette_Pichu);
    LoadCompressedSpriteSheet(&sLC_SpriteSheet_Wooper);
    LoadSpritePalette(&sLC_SpritePalette_Wooper);
    CrystalIntro_LoadPanorama(taskId);
    CrystalIntro_CreateGrassFgStrip(taskId);
    // Fade in from the black gap between scenes
    BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
    gTasks[taskId].tTimer = 0;
    gTasks[taskId].func = Task_CrystalScene_SuicuneRun;
}

static void Task_CrystalScene_SuicuneRun(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    if (tTimer >= 0x70)
    {
        // Matches Crystal's IntroScene8 .finish, as Suicune exits
        PlaySE(SE_INTROSUICUNE2);
        gTasks[taskId].func = Task_CrystalScene_Grass_Load;
        return;
    }
    if (tTimer < 0x40)
    {
        // Keep scrolling until the camera "stops" to watch Suicune
        if (tTimer & 1)
            tTreeX++;
        tGrassX += 2;
        CrystalIntro_UpdatePanoramaScroll(tTreeX, tGrassX);
        SetGpuReg(REG_OFFSET_BG1HOFS, tGrassX); // grass strip scrolls with the band
    }
    else if (tTimer == 0x40)
    {
        u8 spriteId = CreateSprite(&sLC_SpriteTemplate_Suicune, DISPLAY_WIDTH + 64, 107, 1);
        if (spriteId != MAX_SPRITES)
            gSprites[spriteId].sState = LC_SUICUNE_RUN;
        PlaySE(SE_INTROSUICUNE3);
    }
    tTimer++;
}

//------------------------------------------------- scene: Pichu and Wooper

static void Task_CrystalScene_Grass_Load(u8 taskId)
{
    // Same panorama and grass strip stay loaded; the camera just sits still now
    gTasks[taskId].tTimer = 0;
    gTasks[taskId].func = Task_CrystalScene_Grass;
}

static void Task_CrystalScene_Grass(u8 taskId)
{
    static const u32 *const grassFrames[] = {sLC_Grass1Gfx, sLC_Grass2Gfx, sLC_Grass3Gfx, sLC_Grass2Gfx};
    s16 *data = gTasks[taskId].data;

    // Fade out to black before the Unown scene
    if (tTimer == 0xC0 - 32)
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
    if (tTimer >= 0xC0)
    {
        if (!gPaletteFade.active)
            gTasks[taskId].func = Task_CrystalScene_Unowns_Load;
        return;
    }
    // Rustle the grass tiles as the Pokémon stir
    if (tTimer < 36 && (tTimer & 3) == 0)
        CpuCopy16(grassFrames[(tTimer >> 2) & 3], (void *)(BG_CHAR_ADDR(0) + 9 * TILE_SIZE_4BPP), 4 * TILE_SIZE_4BPP);
    if (tTimer == 0x20)
    {
        u8 spriteId = CreateSprite(&sLC_SpriteTemplate_Wooper, 76, 132, 1);
        if (spriteId != MAX_SPRITES)
        {
            gSprites[spriteId].oam.priority = 1; // behind the BG1 grass strip
            gSprites[spriteId].sHopHeight = LC_HOP_HEIGHT_WOOPER;
        }
        PlaySE(SE_INTROPICHU);
    }
    if (tTimer == 0x40)
    {
        u8 spriteId = CreateSprite(&sLC_SpriteTemplate_Pichu, 172, 132, 1);
        if (spriteId != MAX_SPRITES)
        {
            gSprites[spriteId].oam.priority = 1; // behind the BG1 grass strip
            gSprites[spriteId].sHopHeight = LC_HOP_HEIGHT_PICHU;
        }
        PlaySE(SE_INTROPICHU);
    }
    tTimer++;
}

//------------------------------------------------- scene: many Unowns

static void Task_CrystalScene_Unowns_Load(u8 taskId)
{
    ResetSpriteData();
    FreeAllSpritePalettes();
    ScanlineEffect_Stop();
    CrystalIntro_BlackenBgPals();
    CrystalIntro_LoadBg(sLC_UnownsTiles, sLC_UnownsMap);
    CrystalIntro_InitBg(LC_BGCNT_256);
    gTasks[taskId].tTimer = 0;
    gTasks[taskId].func = Task_CrystalScene_Unowns;
}

// Sound cues for the many-Unowns scene, matching Crystal's IntroScene12
static const struct
{
    u16 frame;
    u16 song;
} sLC_UnownsSceneSounds[] =
    {
        {0x00, SE_INTROUNOWN3},
        {0x20, SE_INTROUNOWN2},
        {0x40, SE_INTROUNOWN1},
        {0x60, SE_INTROUNOWN2},
        {0x80, SE_INTROUNOWN3},
        {0x90, SE_INTROUNOWN2},
        {0xA0, SE_INTROUNOWN1},
        {0xB0, SE_INTROUNOWN2},
};

static void Task_CrystalScene_Unowns(u8 taskId)
{
    s16 *data = gTasks[taskId].data;
    u32 i;

    if (tTimer >= 0xC0)
    {
        gTasks[taskId].func = Task_CrystalScene_Approach_Load;
        return;
    }
    for (i = 0; i < ARRAY_COUNT(sLC_UnownsSceneSounds); i++)
    {
        if (tTimer == sLC_UnownsSceneSounds[i].frame)
        {
            PlaySE(sLC_UnownsSceneSounds[i].song);
            break;
        }
    }
    if (tTimer < 0x80)
    {
        // One Unown at a time, palettes 0-3
        CrystalIntro_UnownFadePal((tTimer >> 5) & 3, (tTimer & 0x1F) << 1);
    }
    else
    {
        // Double speed, palettes 4-7
        CrystalIntro_UnownFadePal(4 + ((tTimer >> 4) & 3), (tTimer & 0xF) << 2);
    }
    tTimer++;
}

//------------------------------------------- scene: Suicune runs and jumps

#define LC_APPROACH_LEN 204   // bars 0-3 (was 0x80)
#define LC_JUMP_LEN 252       // bars 4-8 (was 0x80)
#define LC_CLOSE_LEN 152      // bars 9-11 (was 0x60)
#define LC_BACK_LEN 408       // bars 12-19 (was 0x98)
#define LC_FADE_OUT_LEAD 21

static void Task_CrystalScene_Approach_Load(u8 taskId)
{
    u8 spriteId;

    ResetSpriteData();
    FreeAllSpritePalettes();
    // Make sure the last Unown fade step is fully black while VRAM is swapped
    CrystalIntro_BlackenBgPals();
    LoadCompressedSpriteSheet(&sLC_SpriteSheet_Suicune);
    LoadSpritePalette(&sLC_SpritePalette_Suicune);
    CrystalIntro_LoadBg(sLC_BackgroundTiles, sLC_BackgroundMap);
    LoadPalette(sLC_BackgroundPal, BG_PLTT_ID(0), sizeof(sLC_BackgroundPal));
    CrystalIntro_InitBg(LC_BGCNT_256);
    SetGpuReg(REG_OFFSET_BG0HOFS, 0);
    spriteId = CreateSprite(&sLC_SpriteTemplate_Suicune, LC_SCREEN_X + 88, 107, 1);
    if (spriteId != MAX_SPRITES)
        gSprites[spriteId].sState = LC_SUICUNE_IDLE;
    gTasks[taskId].tSpriteId = spriteId;
    gTasks[taskId].tScroll = 0;
    // Fade in from the black gap between scenes
    BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
    m4aSongNumStart(MUS_INTRO);
    gTasks[taskId].tTimer = 0;
    gTasks[taskId].func = Task_CrystalScene_Approach;
}

static void Task_CrystalScene_Approach(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    if (tTimer == LC_APPROACH_LEN - LC_FADE_OUT_LEAD)
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
    if (tTimer >= LC_APPROACH_LEN)
    {
        if (!gPaletteFade.active)
            gTasks[taskId].func = Task_CrystalScene_Jump_Load;
        return;
    }
    // The whole background rushes by while Suicune runs
    tScroll -= 10;
    SetGpuReg(REG_OFFSET_BG0HOFS, tScroll);
    if (tTimer == LC_APPROACH_LEN - 0x40)
        gSprites[gTasks[taskId].tSpriteId].sState = LC_SUICUNE_RUN_SLOW;
    if (tTimer == LC_APPROACH_LEN - 0x20)
    {
        gSprites[gTasks[taskId].tSpriteId].sState = LC_SUICUNE_DASH;
        PlaySE(SE_INTROSUICUNE4);
    }
    tTimer++;
}

//------------------------------------------------- scene: Suicune's leap

static void Task_CrystalScene_Jump_Load(u8 taskId)
{
    ResetSpriteData();
    FreeAllSpritePalettes();
    LoadCompressedSpriteSheet(&sLC_SpriteSheet_UnownBack);
    LoadSpritePalette(&sLC_SpritePalette_UnownBack);
    DecompressDataWithHeaderVram(sLC_SuicuneJumpTiles, (void *)BG_CHAR_ADDR(0));
    CrystalIntro_MakeOrangeTransparent(LC_SUICUNE_JUMP_NUM_TILES);
    DecompressDataWithHeaderVram(sLC_SuicuneJumpMap, (void *)BG_SCREEN_ADDR(28));
    DecompressDataWithHeaderVram(sLC_SuicuneJumpMap2, (void *)BG_SCREEN_ADDR(29));
    LoadPalette(sLC_SuicunePal, BG_PLTT_ID(0), sizeof(sLC_SuicunePal));
    // Orange backdrop so transparent tiles match the scene's orange background
    gPlttBufferUnfaded[0] = RGB(24, 12, 9);
    gPlttBufferFaded[0] = RGB(24, 12, 9);
    CrystalIntro_InitBg(LC_BGCNT_256);
    CrystalIntro_CreateSpeedLines(taskId);
    CreateSprite(&sLC_SpriteTemplate_UnownBack, LC_SCREEN_X + 40, LC_SCREEN_Y + 64, 1);
    // Fade in from the black gap between scenes
    BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
    gTasks[taskId].tScroll = 136; // scene slides up into view
    SetGpuReg(REG_OFFSET_BG0VOFS, gTasks[taskId].tScroll);
    gTasks[taskId].tMapFrame = 0;
    gTasks[taskId].tTimer = 0;
    gTasks[taskId].func = Task_CrystalScene_Jump;
}

static void Task_CrystalScene_Jump(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    if (tTimer == LC_JUMP_LEN - LC_FADE_OUT_LEAD)
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
    if (tTimer >= LC_JUMP_LEN)
    {
        if (!gPaletteFade.active)
            gTasks[taskId].func = Task_CrystalScene_Close_Load;
        return;
    }
    CrystalIntro_ScrollSpeedLines(taskId);
    if (tTimer < 14)
    {
        tScroll += 8;
        SetGpuReg(REG_OFFSET_BG0VOFS, tScroll);
    }
    // Two-frame BG animation of Suicune leaping
    if ((tTimer & 3) == 0)
    {
        tMapFrame ^= 1;
        SetGpuReg(REG_OFFSET_BG0CNT, tMapFrame ? LC_BGCNT_ALT : LC_BGCNT_256);
    }
    tTimer++;
}

//------------------------------------------------- scene: close-up pan

// How far the close-up pans to the right as the artwork slides in.
#define LC_CLOSE_PAN 56
#define LC_CLOSE_PAN_SPEED 2 // slower than Crystal's 8px/frame, since the scene holds longer

static void Task_CrystalScene_Close_Load(u8 taskId)
{
    ResetSpriteData();
    FreeAllSpritePalettes();
    DecompressDataWithHeaderVram(sLC_SuicuneCloseTiles, (void *)BG_CHAR_ADDR(0));
    DecompressDataWithHeaderVram(sLC_SuicuneCloseMap, (void *)BG_SCREEN_ADDR(28));
    LoadPalette(sLC_SuicuneClosePal, BG_PLTT_ID(0), sizeof(sLC_SuicuneClosePal));
    CrystalIntro_InitBg(LC_BGCNT_512);
    gTasks[taskId].tScroll = -LC_SCREEN_X;
    SetGpuReg(REG_OFFSET_BG0HOFS, gTasks[taskId].tScroll);
    // Fade in from the black gap between scenes
    BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
    gTasks[taskId].tTimer = 0;
    gTasks[taskId].func = Task_CrystalScene_Close;
}

static void Task_CrystalScene_Close(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    if (tTimer == LC_CLOSE_LEN - LC_FADE_OUT_LEAD)
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
    if (tTimer >= LC_CLOSE_LEN)
    {
        // gTasks[taskId].func = Task_CrystalScene_Back_Load;
        if (!gPaletteFade.active)
            gTasks[taskId].func = Task_CrystalScene_Back_Load;
        return;
    }
    if (tScroll < -LC_SCREEN_X + LC_CLOSE_PAN)
    {
        tScroll += LC_CLOSE_PAN_SPEED;
        SetGpuReg(REG_OFFSET_BG0HOFS, tScroll);
    }
    tTimer++;
}

//------------------------------------------- scene: Suicune from behind

// The Unowns materialize during the song's rising climax (bars 16-18)
#define LC_BACK_UNOWN_START 208
#define LC_BACK_UNOWN_INTERVAL 24
#define LC_BACK_NUM_UNOWNS 6

static void Task_CrystalScene_Back_Load(u8 taskId)
{
    ResetSpriteData();
    FreeAllSpritePalettes();
    DecompressDataWithHeaderVram(sLC_SuicuneBackTiles, (void *)BG_CHAR_ADDR(0));
    CrystalIntro_MakeOrangeTransparent(LC_SUICUNE_BACK_NUM_TILES);
    DecompressDataWithHeaderVram(sLC_SuicuneBackMap, (void *)BG_SCREEN_ADDR(28));
    DecompressDataWithHeaderVram(sLC_SuicuneBackMap2, (void *)BG_SCREEN_ADDR(29));
    LoadPalette(sLC_SuicunePal, BG_PLTT_ID(0), sizeof(sLC_SuicunePal));
    // Orange backdrop so transparent tiles match the scene's orange background
    gPlttBufferUnfaded[0] = RGB(24, 12, 9);
    gPlttBufferFaded[0] = RGB(24, 12, 9);
    CrystalIntro_InitBg(LC_BGCNT_256);
    CrystalIntro_CreateSpeedLines(taskId);
    gTasks[taskId].tScroll = -48; // pans up to center on Suicune
    SetGpuReg(REG_OFFSET_BG0VOFS, gTasks[taskId].tScroll);
    // Fade in from the black gap between scenes
    BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
    gTasks[taskId].tTimer = 0;
    gTasks[taskId].func = Task_CrystalScene_Back;
}

static void Task_CrystalScene_Back(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    if (tTimer >= LC_BACK_LEN)
    {
        gTasks[taskId].tTimer = 0;
        gTasks[taskId].tState = 0;
        gTasks[taskId].func = Task_CrystalScene_Silhouette;
        return;
    }
    CrystalIntro_ScrollSpeedLines(taskId);
    // Pan up at half of Crystal's speed; the scene holds much longer now
    if ((tTimer & 1) && tScroll < (s16)-LC_SCREEN_Y)
    {
        tScroll++;
        SetGpuReg(REG_OFFSET_BG0VOFS, tScroll);
    }
    // Unowns materialize around Suicune
    if (tTimer >= LC_BACK_UNOWN_START && tTimer < LC_BACK_UNOWN_START + LC_BACK_NUM_UNOWNS * LC_BACK_UNOWN_INTERVAL
     && (tTimer - LC_BACK_UNOWN_START) % LC_BACK_UNOWN_INTERVAL == 0)
    {
        u8 palNum = 2 + (tTimer - LC_BACK_UNOWN_START) / LC_BACK_UNOWN_INTERVAL;
        u32 i;
        if (palNum <= 7)
        {
            for (i = 0; i < 4; i++)
            {
                gPlttBufferUnfaded[BG_PLTT_ID(palNum) + 1 + i] = sLC_AppearUnownColors[i];
                gPlttBufferFaded[BG_PLTT_ID(palNum) + 1 + i] = sLC_AppearUnownColors[i];
            }
        }
    }
    tTimer++;
}

//------------------------------------- scene: silhouette, then fade to white

#define LC_SUICUNE_BACK_PALETTE 1
#define LC_SILHOUETTE_FADE_FRAMES 48 // Suicune darkens over the held note of bars 20-21
#define LC_SILHOUETTE_HOLD_FRAMES 8
#define LC_WHITE_HOLD_FRAMES 96 // covers the final chord and the song's trailing bar

static void Task_CrystalScene_Silhouette(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    switch (gTasks[taskId].tState)
    {
    case 0:
        // Suicune fades to a silhouette as it leaps away
        CrystalIntro_ScrollSpeedLines(taskId);
        BlendPalettes(1 << LC_SUICUNE_BACK_PALETTE, tTimer * 16 / LC_SILHOUETTE_FADE_FRAMES, RGB_BLACK);
        if (++tTimer > LC_SILHOUETTE_FADE_FRAMES)
        {
            // Keep the silhouette as the source for the fade to white
            CpuCopy16(&gPlttBufferFaded[BG_PLTT_ID(LC_SUICUNE_BACK_PALETTE)], &gPlttBufferUnfaded[BG_PLTT_ID(LC_SUICUNE_BACK_PALETTE)], PLTT_SIZE_4BPP);
            tTimer = 0;
            gTasks[taskId].tState++;
        }
        break;
    case 1:
        CrystalIntro_ScrollSpeedLines(taskId);
        if (++tTimer >= LC_SILHOUETTE_HOLD_FRAMES)
        {
            // Crystal clears its OBJs here, before the fade to white
            ClearGpuRegBits(REG_OFFSET_DISPCNT, DISPCNT_BG1_ON);
            tTimer = 0;
            gTasks[taskId].tState++;
        }
        break;
    case 2:
        if (tTimer == 0)
        {
            BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_WHITEALPHA);
        }
        if (++tTimer >= 0x21)
        {
            tTimer = 0;
            gTasks[taskId].tState++;
        }
        break;
    case 3:
        // Hold the white screen for a moment, then go to the title screen
        if (++tTimer >= LC_WHITE_HOLD_FRAMES)
        {
            DestroyTask(taskId);
            SetMainCallback2(MainCB2_EndIntro);
        }
        break;
    }
}

#undef sTimer
#undef sMatrix
#undef sRadius
#undef sDelay
#undef tTimer
#undef tTreeX
#undef tGrassX
#undef tSpriteId
#undef tScroll
#undef tMapFrame
#undef tSpeedLinesY

//==============================================================================
// Misc helpers
//==============================================================================

static void IntroResetGpuRegs(void)
{
    SetGpuReg(REG_OFFSET_DISPCNT, 0);
    SetGpuReg(REG_OFFSET_BG3HOFS, 0);
    SetGpuReg(REG_OFFSET_BG3VOFS, 0);
    SetGpuReg(REG_OFFSET_BG2HOFS, 0);
    SetGpuReg(REG_OFFSET_BG2VOFS, 0);
    SetGpuReg(REG_OFFSET_BG1HOFS, 0);
    SetGpuReg(REG_OFFSET_BG1VOFS, 0);
    SetGpuReg(REG_OFFSET_BG0HOFS, 0);
    SetGpuReg(REG_OFFSET_BG0VOFS, 0);
    SetGpuReg(REG_OFFSET_BLDCNT, 0);
    SetGpuReg(REG_OFFSET_BLDALPHA, 0);
    SetGpuReg(REG_OFFSET_BLDY, 0);
}

void PanFadeAndZoomScreen(u16 screenX, u16 screenY, u16 zoom, u16 alpha)
{
    struct BgAffineSrcData src;
    struct BgAffineDstData dest;

    src.texX = 0x8000;
    src.texY = 0x8000;
    src.scrX = screenX;
    src.scrY = screenY;
    src.sx = zoom;
    src.sy = zoom;
    src.alpha = alpha;
    BgAffineSet(&src, &dest, 1);
    SetGpuReg(REG_OFFSET_BG2PA, dest.pa);
    SetGpuReg(REG_OFFSET_BG2PB, dest.pb);
    SetGpuReg(REG_OFFSET_BG2PC, dest.pc);
    SetGpuReg(REG_OFFSET_BG2PD, dest.pd);
    SetGpuReg(REG_OFFSET_BG2X_L, dest.dx);
    SetGpuReg(REG_OFFSET_BG2X_H, dest.dx >> 16);
    SetGpuReg(REG_OFFSET_BG2Y_L, dest.dy);
    SetGpuReg(REG_OFFSET_BG2Y_H, dest.dy >> 16);
}
