#include "global.h"
#include "malloc.h"
#include "decompress.h"
#include "bg.h"
#include "palette.h"
#include "trig.h"
#include "gpu_regs.h"
#include "menu.h"
#include "window.h"
#include "pokegear.h"
#include "graphics.h"
#include "sound.h"
#include "gym_leader_rematch.h"
#include "window.h"
#include "strings.h"
#include "scanline_effect.h"
#include "rtc.h"
#include "init_clock.h"
#include "constants/songs.h"
#include "constants/rgb.h"

#define GFXTAG_BLUE_LIGHT 1
#define GFXTAG_OPTIONS    3

#define PALTAG_BLUE_LIGHT 3
//#define PALTAG_OPTIONS_DEFAULT 4 // Includes green for Region Map
//#define PALTAG_OPTIONS_BEIGE 7
//#define PALTAG_OPTIONS_RED 8
#define PALTAG_OPTIONS_DEFAULT 4 // All option icons share one palette

#define PALTAG_OPTIONS_START PALTAG_OPTIONS_DEFAULT

//#define NUM_OPTION_SUBSPRITES 4
#define NUM_OPTION_SUBSPRITES 1 // Each option is a single icon

//#define OPTION_DEFAULT_X   140
//#define OPTION_SELECTED_X  130
//#define OPTION_EXIT_X      (DISPLAY_WIDTH + 16)

// The option icons are 33x30. They're drawn at the left of a 64x32 sprite, one pixel below its top.
// The icons form a column along the left edge of the screen, and an icon's leftmost 4 pixels
// are off screen unless it's selected. The X positions below are of the sprite's center.
#define OPTION_ICON_WIDTH   33
#define OPTION_ICON_HEIGHT  30
#define OPTION_DEFAULT_X   (32 - 4)
#define OPTION_SELECTED_X  32
#define OPTION_EXIT_X      (-32)

// The clock is drawn on a window. These positions are relative to that window.
#define CLOCK_DAY_X             18 // Left edge of the box for the day of the week
#define CLOCK_DAY_Y             23
#define CLOCK_DAY_WIDTH         149
#define CLOCK_DIGITS_Y          59
#define CLOCK_MERIDIEM_X        116
#define CLOCK_MERIDIEM_Y        61

#define CLOCK_DIGIT_WIDTH       11
#define CLOCK_DIGIT_HEIGHT      16
//#define CLOCK_MERIDIEM_WIDTH    9
#define CLOCK_MERIDIEM_WIDTH    10
#define CLOCK_MERIDIEM_HEIGHT   12

// Cells of clock_digits.png. Each one is 16x16.
enum
{
    CLOCK_CELL_BLANK, // A digit with no lit segments
    CLOCK_CELL_0,
    CLOCK_CELL_AM = CLOCK_CELL_0 + 10,
    CLOCK_CELL_PM,
    CLOCK_CELL_COUNT
};
#define CLOCK_CELL_SIZE 16

struct Pokegear_MenuGfx
{
    bool32 (*isTaskActiveCB)(void);
    u32 loopedTaskId;
    u16 optionDescWindowId;
    u16 clockWindowId;
    u8 clockTaskId;
    s8 clockHours;   // Time currently shown on the clock
    s8 clockMinutes;
    u8 bg3ScrollTaskId;
    u8 cursorPos;
    u8 numIconsBlending;
    bool8 pokegearAlreadyOpen;
    bool32 iconVisible[MAX_POKEGEAR_MENUITEMS];
    struct Sprite *blueLightSprite;
    struct Sprite *iconSprites[MAX_POKEGEAR_MENUITEMS][NUM_OPTION_SUBSPRITES];
    u8 bg1TilemapBuffer[BG_SCREEN_SIZE];
};

static struct Pokegear_MenuGfx * OpenPokegearMenu(void);
static bool32 GetCurrentLoopedTaskActive(void);
static u32 LoopedTask_OpenMenu(s32);
static u32 LoopedTask_MoveMenuCursor(s32);
static u32 LoopedTask_OpenPokegearFeature(s32);
static void LoadPokegearOptionPalettes(void);
static void FreeAndDestroyMainMenuSprites(void);
static void CreateMenuOptionSprites(void);
static void DestroyMenuOptionSprites(void);
static void DrawCurrentMenuOptionLabels(void);
static void DrawOptionLabelGfx(const u16 *const *, s32, s32);
static void StartOptionAnimations_Enter(void);
static void StartOptionAnimations_CursorMoved(void);
static void StartOptionAnimations_Exit(void);
static void StartOptionSlide(struct Sprite **, s32, s32, s32);
//static void StartOptionZoom(struct Sprite **);
static bool32 AreMenuOptionSpritesMoving(void);
static void SetOptionInvisibility(struct Sprite **, bool32);
static void SpriteCB_OptionSlide(struct Sprite *);
//static void SpriteCB_OptionZoom(struct Sprite *);
//static void Task_OptionBlend(u8);
//static void CreateMatchCallBlueLightSprite(void);
//static void SpriteCB_BlinkingBlueLight(struct Sprite *);
//static void DestroyRematchBlueLightSprite(void);
static void AddOptionDescriptionWindow(void);
static void PrintCurrentOptionDescription(void);
static void AddClockWindow(void);
static void DrawClock(void);
static void Task_UpdateClock(u8);
static bool32 IsDma3ManagerBusyWithBgCopy_(void);
static void CreateMovingBgDotsTask(void);
static void DestroyMovingDotsBgTask(void);
static void Task_MoveBgDots(u8);
static void SetupPokegearMenuScanlineEffects(void);
static void DestroyMenuOptionGlowTask(void);
static void ResetBldCnt(void);
static void Task_CurrentMenuOptionGlow(u8);
static void SetMenuOptionGlow(void);

static const u16 sPokegearBgDotsPal[] = INCGFX_U16("graphics/pokegear/bg_dots.png", ".gbapal");
static const u32 sPokegearBgDotsTiles[] = INCGFX_U32("graphics/pokegear/bg_dots.png", ".4bpp.smol");
static const u32 sPokegearBgDotsTilemap[] = INCGFX_U32("graphics/pokegear/bg_dots.bin", ".smolTM");
//static const u16 sPokegearDeviceBgPal[] = INCGFX_U16("graphics/pokegear/device_outline.png", ".gbapal");
//static const u32 sPokegearDeviceBgTiles[] = INCGFX_U32("graphics/pokegear/device_outline.png", ".4bpp.smol", "-num_tiles 53 -Wnum_tiles");
//static const u32 sPokegearDeviceBgTilemap[] = INCGFX_U32("graphics/pokegear/device_outline_map.bin", ".smolTM");
// The blue light was part of the device outline, so it isn't shown either
//static const u16 sMatchCallBlueLightPal[] = INCGFX_U16("graphics/pokegear/blue_light.png", ".gbapal");
//static const u32 sMatchCallBlueLightTiles[] = INCGFX_U32("graphics/pokegear/blue_light.png", ".4bpp.smol");
static const u16 sPokegearMenuIcons_Pal[] = INCGFX_U16("graphics/pokegear/main_menu/icons.png", ".gbapal");
static const u32 sPokegearMenuIcons_Gfx[] = INCGFX_U32("graphics/pokegear/main_menu/icons.png", ".4bpp.smol");
// The clock's panel and digits share the panel's palette, and aren't compressed since they're drawn on a window
static const u16 sPokegearClock_Pal[] = INCGFX_U16("graphics/pokegear/main_menu/clock_panel.png", ".gbapal");
static const u32 sPokegearClockPanel_Gfx[] = INCGFX_U32("graphics/pokegear/main_menu/clock_panel.png", ".4bpp");
static const u32 sPokegearClockDigits_Gfx[] = INCGFX_U32("graphics/pokegear/main_menu/clock_digits.png", ".4bpp");

static const struct BgTemplate sPokegearMainMenuBgTemplates[] = {
    {
        .bg = 1,
        .charBaseIndex = 1,
        .mapBaseIndex = 15,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 1,
        .baseTile = 0x000
    //}, {
    //    .bg = 2,
    //    .charBaseIndex = 2,
    //    .mapBaseIndex = 23,
    //    .screenSize = 0,
    //    .paletteMode = 0,
    //    .priority = 2,
    //    .baseTile = 0x000
    }, {
        .bg = 3,
        .charBaseIndex = 3,
        .mapBaseIndex = 31,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 3,
        .baseTile = 0x000
    }
};

static const LoopedTask sMenuHandlerLoopTaskFuncs[] =
{
    [POKEGEAR_MENU_FUNC_NONE]                  = NULL,
    [POKEGEAR_MENU_FUNC_MOVE_CURSOR]           = LoopedTask_MoveMenuCursor,
    [POKEGEAR_MENU_FUNC_OPEN_FEATURE]          = LoopedTask_OpenPokegearFeature
};

static const struct CompressedSpriteSheet sPokegearOptionsSpriteSheets[] =
{
    {
        //.data = gPokegearOptions_Gfx,
        //.size = 0x0C00,
        .data = sPokegearMenuIcons_Gfx,
        .size = 0x1000,
        .tag = GFXTAG_OPTIONS
    },
    //{
    //    .data = sMatchCallBlueLightTiles,
    //    .size = 0x0100,
    //    .tag = GFXTAG_BLUE_LIGHT
    //}
};

static const struct SpritePalette sPokegearOptionsSpritePalettes[] =
{
    //{&gPokegearOptions_Pal[0x00], PALTAG_OPTIONS_DEFAULT},
    //{&gPokegearOptions_Pal[0x30], PALTAG_OPTIONS_BEIGE},
    //{&gPokegearOptions_Pal[0x40], PALTAG_OPTIONS_RED},
    //{sMatchCallBlueLightPal, PALTAG_BLUE_LIGHT},
    {sPokegearMenuIcons_Pal, PALTAG_OPTIONS_DEFAULT},
    {}
};

// Tile number, palette tag offset
//static const u16 sOptionsLabelGfx_RegionMap[] = {0x000, PALTAG_OPTIONS_DEFAULT - PALTAG_OPTIONS_START};
//static const u16 sOptionsLabelGfx_MatchCall[] = {0x020, PALTAG_OPTIONS_RED - PALTAG_OPTIONS_START};
//static const u16 sOptionsLabelGfx_SwitchOff[] = {0x040, PALTAG_OPTIONS_BEIGE - PALTAG_OPTIONS_START};
static const u16 sOptionsLabelGfx_SwitchOff[] = {0x000, PALTAG_OPTIONS_DEFAULT - PALTAG_OPTIONS_START};
static const u16 sOptionsLabelGfx_RegionMap[] = {0x020, PALTAG_OPTIONS_DEFAULT - PALTAG_OPTIONS_START};
static const u16 sOptionsLabelGfx_MatchCall[] = {0x040, PALTAG_OPTIONS_DEFAULT - PALTAG_OPTIONS_START};
static const u16 sOptionsLabelGfx_Radio[]     = {0x060, PALTAG_OPTIONS_DEFAULT - PALTAG_OPTIONS_START};

struct
{
    u16 yStart;
    u16 deltaY;
} static const sPokegearMenuOptionLabelGfx[POKEGEAR_MENU_TYPE_COUNT] =
{
    //[POKEGEAR_MENU_TYPE_DEFAULT] =
    //{
    //    .yStart = 42,
    //    .deltaY = 20,
    //    .gfx = {
    //        sOptionsLabelGfx_RegionMap,
    //        sOptionsLabelGfx_Condition,
    //        sOptionsLabelGfx_SwitchOff
    //    }
    //},
    //[POKEGEAR_MENU_TYPE_UNLOCK_MC] =
    //{
    //    .yStart = 42,
    //    .deltaY = 20,
    //    .gfx = {
    //        sOptionsLabelGfx_RegionMap,
    //        sOptionsLabelGfx_Condition,
    //        sOptionsLabelGfx_MatchCall,
    //        sOptionsLabelGfx_SwitchOff
    //    }
    //},
    //[POKEGEAR_MENU_TYPE_UNLOCK_MC_RIBBONS] =
    //{
    //    .yStart = 42,
    //    .deltaY = 20,
    //    .gfx = {
    //        sOptionsLabelGfx_RegionMap,
    //        sOptionsLabelGfx_Condition,
    //        sOptionsLabelGfx_MatchCall,
    //        sOptionsLabelGfx_Ribbons,
    //        sOptionsLabelGfx_SwitchOff
    //    }
    //},
    // Main menu labels are filled in at runtime from sMainMenuOptionLabelGfx
    [POKEGEAR_MENU_TYPE_DEFAULT] =
    {
        //.yStart = 42,
        //.deltaY = 20,
        // The icons start just below the header, one pixel apart
        .yStart = 48,
        .deltaY = OPTION_ICON_HEIGHT + 1,
    },
};

static const u16 *const sMainMenuOptionLabelGfx[] =
{
    [POKEGEAR_MENUITEM_MAP]        = sOptionsLabelGfx_RegionMap,
    [POKEGEAR_MENUITEM_MATCH_CALL] = sOptionsLabelGfx_MatchCall,
    [POKEGEAR_MENUITEM_RADIO]      = sOptionsLabelGfx_Radio,
    [POKEGEAR_MENUITEM_SWITCH_OFF] = sOptionsLabelGfx_SwitchOff,
};

static const struct WindowTemplate sOptionDescWindowTemplate =
{
    .bg = 1,
    //.tilemapLeft = 3,
    .tilemapLeft = 5, // The box is to the right of the option icons
    .tilemapTop = 17,
    .width = 24,
    .height = 2,
    .paletteNum = 1,
    .baseBlock = 8
};

// Fills the space between the option icons, the header and the option description
static const struct WindowTemplate sClockWindowTemplate =
{
    .bg = 1,
    .tilemapLeft = 5,
    .tilemapTop = 4,
    .width = 24,
    .height = 12,
    .paletteNum = 4,
    .baseBlock = 56
};

static const u8 *const sPageDescriptions[] =
{
    [POKEGEAR_MENUITEM_MAP]        = COMPOUND_STRING("Check the map of the HOENN region"),
    [POKEGEAR_MENUITEM_MATCH_CALL] = COMPOUND_STRING("Call a registered TRAINER."),
    [POKEGEAR_MENUITEM_RADIO]      = COMPOUND_STRING("Listen to the RADIO."),
    [POKEGEAR_MENUITEM_SWITCH_OFF] = COMPOUND_STRING("Put away the POKéGEAR."),
};

static const u8 sOptionDescTextColors[]  = {TEXT_COLOR_GREEN, TEXT_COLOR_BLUE, TEXT_COLOR_LIGHT_GREEN};

// Background, text and shadow colors from the clock's palette
static const u8 sClockDayTextColors[] = {TEXT_COLOR_TRANSPARENT, 10, 11};

// Hours and minutes, relative to the clock's window
static const u8 sClockDigitXPositions[] = {58, 72, 89, 103};

static const struct OamData sOamData_MenuOption =
{
    .y = 0,
    .affineMode = ST_OAM_AFFINE_OFF,
    .objMode = ST_OAM_OBJ_NORMAL,
    .bpp = ST_OAM_4BPP,
    //.shape = SPRITE_SHAPE(32x16),
    .shape = SPRITE_SHAPE(64x32),
    .x = 0,
    //.size = SPRITE_SIZE(32x16),
    .size = SPRITE_SIZE(64x32),
    .tileNum = 0,
    //.priority = 2,
    .priority = 1,
    .paletteNum = 0,
};

#if 0 // The selected option no longer zooms in when it's chosen
static const union AffineAnimCmd sAffineAnim_MenuOption_Normal[] =
{
    AFFINEANIMCMD_FRAME(0x100, 0x100, 0, 0),
    AFFINEANIMCMD_END,
};

static const union AffineAnimCmd sAffineAnim_MenuOption_Zoom[] =
{
    AFFINEANIMCMD_FRAME(0x100, 0x100, 0, 0),
    AFFINEANIMCMD_FRAME(0x10, 0x10, 0, 0x12),
    AFFINEANIMCMD_END,
};

static const union AffineAnimCmd *const sAffineAnims_MenuOption[] =
{
    sAffineAnim_MenuOption_Normal,
    sAffineAnim_MenuOption_Zoom
};
#endif

static const struct SpriteTemplate sMenuOptionSpriteTemplate =
{
    .tileTag = GFXTAG_OPTIONS,
    .paletteTag = PALTAG_OPTIONS_START,
    .oam = &sOamData_MenuOption,
    //.affineAnims = sAffineAnims_MenuOption,
};

#if 0 // The blue light isn't shown
static const struct OamData sBlueLightOamData =
{
    .y = 0,
    .affineMode = ST_OAM_AFFINE_OFF,
    .objMode = ST_OAM_OBJ_NORMAL,
    .bpp = ST_OAM_4BPP,
    .shape = SPRITE_SHAPE(32x16),
    .x = 0,
    .size = SPRITE_SIZE(32x16),
    .tileNum = 0,
    .priority = 2,
    .paletteNum = 0,
};

static const struct SpriteTemplate sMatchCallBlueLightSpriteTemplate =
{
    .tileTag = GFXTAG_BLUE_LIGHT,
    .paletteTag = PALTAG_BLUE_LIGHT,
    .oam = &sBlueLightOamData,
};
#endif

static const struct ScanlineEffectParams sPokegearMainMenuScanlineEffectParams =
{
    &REG_WIN0H,
    ((DMA_ENABLE | DMA_START_HBLANK | DMA_REPEAT | DMA_DEST_RELOAD) << 16) | 1,
    1,
    0
};

#if 0 // Only used for the blue light, which isn't shown
static bool32 AreAnyTrainerRematchesNearby(void)
{
#if FREE_MATCH_CALL == FALSE
    s32 i;

    for (i = 0; i < REMATCH_TABLE_ENTRIES; i++)
    {
        if (GetMatchTableMapSectionId(i) == gMapHeader.regionMapSectionId
            && IsRematchEntryRegistered(i)
            && gSaveBlock1Ptr->trainerRematches[i])
            return TRUE;
    }
#endif //FREE_MATCH_CALL

    return FALSE;
}
#endif

bool32 OpenPokegearMenuInitial(void)
{
    struct Pokegear_MenuGfx *gfx = OpenPokegearMenu();

    if (gfx == NULL)
        return FALSE;

    gfx->pokegearAlreadyOpen = FALSE;
    return TRUE;
}

bool32 OpenPokegearMenuNotInitial(void)
{
    struct Pokegear_MenuGfx *gfx = OpenPokegearMenu();

    if (gfx == NULL)
        return FALSE;

    gfx->pokegearAlreadyOpen = TRUE;
    return TRUE;
}

static struct Pokegear_MenuGfx * OpenPokegearMenu(void)
{
    struct Pokegear_MenuGfx *gfx = AllocSubstruct(POKEGEAR_SUBSTRUCT_MENU_GFX, sizeof(struct Pokegear_MenuGfx));

    if (gfx != NULL)
    {
        gfx->numIconsBlending = 0;
        gfx->loopedTaskId = CreateLoopedTask(LoopedTask_OpenMenu, 1);
        gfx->isTaskActiveCB = GetCurrentLoopedTaskActive;
    }

    return gfx;
}

void CreateMenuHandlerLoopedTask(s32 ltIdx)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    gfx->loopedTaskId = CreateLoopedTask(sMenuHandlerLoopTaskFuncs[ltIdx], 1);
    gfx->isTaskActiveCB = GetCurrentLoopedTaskActive;
}

bool32 IsMenuHandlerLoopedTaskActive(void)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    return gfx->isTaskActiveCB();
}

void FreeMenuHandlerSubstruct2(void)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);

    DestroyMovingDotsBgTask();
    DestroyTask(gfx->clockTaskId);
    RemoveWindow(gfx->clockWindowId);
    RemoveWindow(gfx->optionDescWindowId);
    FreeAndDestroyMainMenuSprites();
    DestroyMenuOptionGlowTask();
    FreePokegearSubstruct(POKEGEAR_SUBSTRUCT_MENU_GFX);
}

static bool32 GetCurrentLoopedTaskActive(void)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);

    return IsLoopedTaskActive(gfx->loopedTaskId);
}

static u32 LoopedTask_OpenMenu(s32 state)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);

    switch (state)
    {
    case 0:
        InitBgTemplates(sPokegearMainMenuBgTemplates, ARRAY_COUNT(sPokegearMainMenuBgTemplates));
        DecompressAndCopyTileDataToVram(1, gPokegearMessageBox_Gfx, 0, 0, 0);
        SetBgTilemapBuffer(1, gfx->bg1TilemapBuffer);
        CopyToBgTilemapBuffer(1, gPokegearMessageBox_Tilemap, 0, 0);
        CopyBgTilemapBufferToVram(1);
        CopyPaletteIntoBufferUnfaded(gPokegearMessageBox_Pal, BG_PLTT_ID(1), PLTT_SIZE_4BPP);
        ChangeBgX(1, 0, BG_COORD_SET);
        ChangeBgY(1, 0, BG_COORD_SET);
        //ChangeBgX(2, 0, BG_COORD_SET);
        //ChangeBgY(2, 0, BG_COORD_SET);
        HideBg(2); // Unused here, and Match Call leaves it showing
        ChangeBgX(3, 0, BG_COORD_SET);
        ChangeBgY(3, 0, BG_COORD_SET);
        return LT_INC_AND_PAUSE;
    //case 1:
    //    if (FreeTempTileDataBuffersIfPossible())
    //        return LT_PAUSE;
    //    DecompressAndCopyTileDataToVram(2, sPokegearDeviceBgTiles, 0, 0, 0);
    //    DecompressAndCopyTileDataToVram(2, sPokegearDeviceBgTilemap, 0, 0, 1);
    //    CopyPaletteIntoBufferUnfaded(sPokegearDeviceBgPal, BG_PLTT_ID(2), sizeof(sPokegearDeviceBgPal));
    //    return LT_INC_AND_PAUSE;
    case 1:
        if (FreeTempTileDataBuffersIfPossible())
            return LT_PAUSE;
        DecompressAndCopyTileDataToVram(3, sPokegearBgDotsTiles, 0, 0, 0);
        DecompressAndCopyTileDataToVram(3, sPokegearBgDotsTilemap, 0, 0, 1);
        CopyPaletteIntoBufferUnfaded(sPokegearBgDotsPal, BG_PLTT_ID(3), sizeof(sPokegearBgDotsPal));
        return LT_INC_AND_PAUSE;
    case 2:
        if (FreeTempTileDataBuffersIfPossible())
            return LT_PAUSE;
        AddOptionDescriptionWindow();
        AddClockWindow();
        CreateMovingBgDotsTask();
        return LT_INC_AND_CONTINUE;
    case 3:
        LoadPokegearOptionPalettes();
        return LT_INC_AND_CONTINUE;
    case 4:
        PrintCurrentOptionDescription();
        CreateMenuOptionSprites();
        //CreateMatchCallBlueLightSprite();
        DrawCurrentMenuOptionLabels();
        return LT_INC_AND_PAUSE;
    case 5:
        if (IsDma3ManagerBusyWithBgCopy_())
            return LT_PAUSE;
        return LT_INC_AND_CONTINUE;
    case 6:
        ShowBg(1);
        //ShowBg(2);
        ShowBg(3);
        if (gfx->pokegearAlreadyOpen)
        {
            PokegearFadeScreen(POKEGEAR_FADE_FROM_BLACK);
        }
        else
        {
            PlaySE(SE_POKEGEAR_ON);
            PokegearFadeScreen(POKEGEAR_FADE_FROM_BLACK_ALL);
        }
        // The main menu has no left header, the option icons are there instead
        //LoadLeftHeaderGfxForIndex(POKEGEAR_GFX_MAIN_MENU);
        return LT_INC_AND_PAUSE;
    case 7:
        if (IsPaletteFadeActive())
            return LT_PAUSE;
        //ShowLeftHeaderGfx(POKEGEAR_GFX_MAIN_MENU, FALSE, FALSE);
        StartOptionAnimations_Enter();
        SetupPokegearMenuScanlineEffects();
        return LT_INC_AND_CONTINUE;
    case 8:
        if (AreMenuOptionSpritesMoving())
            return LT_PAUSE;
        //if (AreLeftHeaderSpritesMoving())
        //    return LT_PAUSE;
        break;
    }
    return LT_FINISH;
}

static u32 LoopedTask_MoveMenuCursor(s32 state)
{
    switch (state)
    {
    case 0:
        SetMenuOptionGlow();
        StartOptionAnimations_CursorMoved();
        PrintCurrentOptionDescription();
        PlaySE(SE_SELECT);
        return LT_INC_AND_PAUSE;
    case 1:
        if (AreMenuOptionSpritesMoving())
            return LT_PAUSE;
        if (IsDma3ManagerBusyWithBgCopy_())
            return LT_PAUSE;
        break;
    }
    return LT_FINISH;
}

// For selecting a feature option from a menu, e.g. the Map, Match Call, etc.
static u32 LoopedTask_OpenPokegearFeature(s32 state)
{
    switch (state)
    {
    case 0:
        PrintHelpBarText(GetHelpBarTextId());
        return LT_INC_AND_PAUSE;
    case 1:
        if (WaitForHelpBar())
            return LT_PAUSE;
        SlideMenuHeaderUp();
        ResetBldCnt();
        StartOptionAnimations_Exit();
        //HideMainOrSubMenuLeftHeader(POKEGEAR_GFX_MAIN_MENU, FALSE);
        PlaySE(SE_SELECT);
        return LT_INC_AND_PAUSE;
    case 2:
        if (AreMenuOptionSpritesMoving())
            return LT_PAUSE;
        //if (AreLeftHeaderSpritesMoving())
        //    return LT_PAUSE;
        PokegearFadeScreen(POKEGEAR_FADE_TO_BLACK);
        return LT_INC_AND_PAUSE;
    case 3:
        if (IsPaletteFadeActive())
            return LT_PAUSE;
        break;
    }
    return LT_FINISH;
}

static void LoadPokegearOptionPalettes(void)
{
    s32 i;

    for (i = 0; i < ARRAY_COUNT(sPokegearOptionsSpriteSheets); i++)
        LoadCompressedSpriteSheet(&sPokegearOptionsSpriteSheets[i]);
    Pokegear_AllocAndLoadPalettes(sPokegearOptionsSpritePalettes);
}

static void FreeAndDestroyMainMenuSprites(void)
{
    FreeSpriteTilesByTag(GFXTAG_OPTIONS);
    //FreeSpriteTilesByTag(GFXTAG_BLUE_LIGHT);
    FreeSpritePaletteByTag(PALTAG_OPTIONS_DEFAULT);
    //FreeSpritePaletteByTag(PALTAG_OPTIONS_BEIGE);
    //FreeSpritePaletteByTag(PALTAG_OPTIONS_RED);
    //FreeSpritePaletteByTag(PALTAG_BLUE_LIGHT);
    DestroyMenuOptionSprites();
    //DestroyRematchBlueLightSprite();
}

static void CreateMenuOptionSprites(void)
{
    s32 i, j;
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);

    for (i = 0; i < MAX_POKEGEAR_MENUITEMS; i++)
    {
        for (j = 0; j < NUM_OPTION_SUBSPRITES; j++)
        {
            u8 spriteId = CreateSprite(&sMenuOptionSpriteTemplate, 0x8c, 20 * i + 40, 3);
            gfx->iconSprites[i][j] = &gSprites[spriteId];
            gSprites[spriteId].x2 = 32 * j;
        }
    }
}

static void DestroyMenuOptionSprites(void)
{
    s32 i, j;
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);

    for (i = 0; i < MAX_POKEGEAR_MENUITEMS; i++)
    {
        for (j = 0; j < NUM_OPTION_SUBSPRITES; j++)
        {
            FreeSpriteOamMatrix(gfx->iconSprites[i][j]);
            DestroySprite(gfx->iconSprites[i][j]);
        }
    }
}

static void DrawCurrentMenuOptionLabels(void)
{
    s32 menuType = GetPokegearMenuType();
    //DrawOptionLabelGfx(sPokegearMenuOptionLabelGfx[menuType].gfx, sPokegearMenuOptionLabelGfx[menuType].yStart, sPokegearMenuOptionLabelGfx[menuType].deltaY);
    const u16 *mainMenuGfx[MAX_POKEGEAR_MENUITEMS] = {};
    const u8 *items;
    u32 i, count = GetPokegearMainMenuItems(&items);

    for (i = 0; i < count; i++)
        mainMenuGfx[i] = sMainMenuOptionLabelGfx[items[i]];
    DrawOptionLabelGfx(mainMenuGfx, sPokegearMenuOptionLabelGfx[menuType].yStart, sPokegearMenuOptionLabelGfx[menuType].deltaY);
}

static void DrawOptionLabelGfx(const u16 *const *optionGfx, s32 yPos, s32 deltaY)
{
    s32 i, j;
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    s32 baseTile = GetSpriteTileStartByTag(GFXTAG_OPTIONS);

    for (i = 0; i < MAX_POKEGEAR_MENUITEMS; i++)
    {
        if (*optionGfx != NULL)
        {
            for (j = 0; j < NUM_OPTION_SUBSPRITES; j++)
            {
                gfx->iconSprites[i][j]->oam.tileNum = (*optionGfx)[0] + baseTile + 8 * j;
                gfx->iconSprites[i][j]->oam.paletteNum = IndexOfSpritePaletteTag((*optionGfx)[1] + PALTAG_OPTIONS_START);
                gfx->iconSprites[i][j]->invisible = TRUE;
                gfx->iconSprites[i][j]->y = yPos;
                gfx->iconSprites[i][j]->x = OPTION_DEFAULT_X;
                gfx->iconSprites[i][j]->x2 = 32 * j;
            }
            gfx->iconVisible[i] = TRUE;
        }
        else
        {
            for (j = 0; j < NUM_OPTION_SUBSPRITES; j++)
                gfx->iconSprites[i][j]->invisible = TRUE;

            gfx->iconVisible[i] = FALSE;
        }
        optionGfx++;
        yPos += deltaY;
    }
}

static void StartOptionAnimations_Enter(void)
{
    s32 i;
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    s32 cursorPos = GetPokegearCursorPos();
    s32 iconCount = 0;
    s32 x;

    for (i = 0; i < MAX_POKEGEAR_MENUITEMS; i++)
    {
        if (gfx->iconVisible[i])
        {
            if (iconCount++ == cursorPos)
            {
                x = OPTION_SELECTED_X;
                gfx->cursorPos = i;
            }
            else
            {
                // Not selected, set default position
                x = OPTION_DEFAULT_X;
            }

            // Slide new options in
            StartOptionSlide(gfx->iconSprites[i], OPTION_EXIT_X, x, 12);
            SetOptionInvisibility(gfx->iconSprites[i], FALSE);
        }
        else
        {
            SetOptionInvisibility(gfx->iconSprites[i], TRUE);
        }
    }
}

static void StartOptionAnimations_CursorMoved(void)
{
    s32 i;
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    s32 prevPos = GetPokegearCursorPos();
    s32 newPos;

    // Get the index of the next visible option
    for (i = 0, newPos = 0; i < MAX_POKEGEAR_MENUITEMS; i++)
    {
        if (gfx->iconVisible[i])
        {
            if (newPos == prevPos)
            {
                newPos = i;
                break;
            }
            newPos++;
        }
    }

    // The selected option slides out a bit and the previously
    // selected option slides back to its original position.
    StartOptionSlide(gfx->iconSprites[gfx->cursorPos], OPTION_SELECTED_X, OPTION_DEFAULT_X, 4);
    StartOptionSlide(gfx->iconSprites[newPos], OPTION_DEFAULT_X, OPTION_SELECTED_X, 4);
    gfx->cursorPos = newPos;
}

static void StartOptionAnimations_Exit(void)
{
    s32 i;
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);

    for (i = 0; i < MAX_POKEGEAR_MENUITEMS; i++)
    {
        if (gfx->iconVisible[i])
        {
            // Unselected options slide out,
            // selected option zooms in
            //if (gfx->cursorPos != i)
            //    StartOptionSlide(gfx->iconSprites[i], OPTION_DEFAULT_X, OPTION_EXIT_X, 8);
            //else
            //    StartOptionZoom(gfx->iconSprites[i]);

            // Unselected options slide out,
            // selected option stays until the screen fades
            if (gfx->cursorPos != i)
                StartOptionSlide(gfx->iconSprites[i], OPTION_DEFAULT_X, OPTION_EXIT_X, 8);
        }
    }
}

static bool32 AreMenuOptionSpritesMoving(void)
{
    s32 i;
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);

    for (i = 0; i < MAX_POKEGEAR_MENUITEMS; i++)
    {
        if (gfx->iconSprites[i][0]->callback != SpriteCallbackDummy)
            return TRUE;
    }

    if (gfx->numIconsBlending != 0)
        return TRUE;

    return FALSE;
}

#define sSlideTime  data[0]
#define sSlideAccel data[1]
#define sSlideSpeed data[2]
#define sSlideEndX  data[7]

static void StartOptionSlide(struct Sprite **sprites, s32 startX, s32 endX, s32 time)
{
    s32 i;

    for (i = 0; i < NUM_OPTION_SUBSPRITES; i++)
    {
        (*sprites)->x = startX;
        (*sprites)->sSlideTime = time;
        (*sprites)->sSlideAccel = 16 * (endX - startX) / time;
        (*sprites)->sSlideSpeed = 16 * startX;
        (*sprites)->sSlideEndX = endX;
        (*sprites)->callback = SpriteCB_OptionSlide;
        sprites++;
    }
}

#if 0 // The selected option no longer zooms in when it's chosen
#define sZoomDelay       data[0]
#define sZoomSetAffine   data[1]
#define sZoomSpeed       data[2]
#define sZoomSubspriteId data[7]

#define tBlendDelay   data[0]
#define tBlendState   data[1]
#define tBlendTarget1 data[2]
#define tBlendTarget2 data[3]
#define tBlendCounter data[4]

// When an option is selected it zooms in and blends away as part
// of the transition to the next screen.
static void StartOptionZoom(struct Sprite **sprites)
{
    s32 i;
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    u8 taskId;

    for (i = 0; i < NUM_OPTION_SUBSPRITES; i++)
    {
        (*sprites)->oam.objMode = ST_OAM_OBJ_BLEND;
        (*sprites)->oam.affineMode = ST_OAM_AFFINE_DOUBLE;
        (*sprites)->callback = SpriteCB_OptionZoom;
        (*sprites)->sZoomDelay = 8;
        (*sprites)->sZoomSetAffine = FALSE;
        (*sprites)->sZoomSubspriteId = i;
        InitSpriteAffineAnim(sprites[0]);
        StartSpriteAffineAnim(sprites[0], 0);
        sprites++;
    }

    SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(16, 0));
    taskId = CreateTask(Task_OptionBlend, 3);
    gTasks[taskId].tBlendDelay = 8;
    gfx->numIconsBlending++;
}
#endif

static void SetOptionInvisibility(struct Sprite **sprites, bool32 invisible)
{
    s32 i;

    for (i = 0; i < NUM_OPTION_SUBSPRITES; i++)
    {
        (*sprites)->invisible = invisible;
        sprites++;
    }
}

static void SpriteCB_OptionSlide(struct Sprite *sprite)
{
    sprite->sSlideTime--;
    if (sprite->sSlideTime != -1)
    {
        sprite->sSlideSpeed += sprite->sSlideAccel;
        sprite->x = sprite->sSlideSpeed >> 4;
    }
    else
    {
        sprite->x = sprite->sSlideEndX;
        sprite->callback = SpriteCallbackDummy;
    }
}

#undef sSlideTime
#undef sSlideAccel
#undef sSlideSpeed
#undef sSlideEndX

#if 0 // The selected option no longer zooms in when it's chosen
static void SpriteCB_OptionZoom(struct Sprite *sprite)
{
    s32 temp;
    s32 x;
    if (sprite->sZoomDelay == 0)
    {
        if (!sprite->sZoomSetAffine)
        {
            StartSpriteAffineAnim(sprite, 1);
            sprite->sZoomSetAffine++;
            sprite->sZoomSpeed = 0x100;
            sprite->x += sprite->x2;
            sprite->x2 = 0;
        }
        else
        {
            sprite->sZoomSpeed += 16;
            temp = sprite->sZoomSpeed;
            x = temp >> 3;
            x = (x - 32) / 2;

            // Each subsprite needs to zoom to a different degree/direction
            switch (sprite->sZoomSubspriteId)
            {
            case 0:
                sprite->x2 = -x * 3;
                break;
            case 1:
                sprite->x2 = -x;
                break;
            case 2:
                sprite->x2 = x;
                break;
            case 3:
                sprite->x2 = x * 3;
                break;
            }
            if (sprite->affineAnimEnded)
            {
                sprite->invisible = TRUE;
                FreeOamMatrix(sprite->oam.matrixNum);
                CalcCenterToCornerVec(sprite, sprite->oam.shape, sprite->oam.size, ST_OAM_AFFINE_OFF);
                sprite->oam.affineMode = ST_OAM_AFFINE_OFF;
                sprite->oam.objMode = ST_OAM_OBJ_NORMAL;
                sprite->callback = SpriteCallbackDummy;
            }
        }
    }
    else
    {
        sprite->sZoomDelay--;
    }
}

#undef sZoomDelay
#undef sZoomSetAffine
#undef sZoomSpeed
#undef sZoomSubspriteId

static void Task_OptionBlend(u8 taskId)
{
    s16 *data = gTasks[taskId].data;

    if (tBlendDelay == 0)
    {
        switch (tBlendState)
        {
        case 0:
            tBlendTarget1 = 16;
            tBlendTarget2 = 0;
            SetGpuReg(REG_OFFSET_BLDCNT, BLDCNT_EFFECT_NONE | BLDCNT_TGT2_ALL);
            SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(16, 0));
            tBlendState++;
            break;
        case 1:
            if (tBlendCounter & 1)
            {
                tBlendTarget1 -= 3;
                if (tBlendTarget1 < 0)
                    tBlendTarget1 = 0;
            }
            else
            {
                tBlendTarget2 += 3;
                if (tBlendTarget2 > 16)
                    tBlendTarget2 = 16;
            }
            SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(tBlendTarget1, tBlendTarget2));
            tBlendCounter++;
            if (tBlendCounter == 12)
            {
                ((struct Pokegear_MenuGfx *)GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX))->numIconsBlending--;
                SetGpuReg(REG_OFFSET_BLDALPHA, BLDALPHA_BLEND(0, 16));
                DestroyTask(taskId);
            }
            break;
        }
    }
    else
    {
        tBlendDelay--;
    }
}

#undef tBlendDelay
#undef tBlendState
#undef tBlendTarget1
#undef tBlendTarget2
#undef tBlendCounter
#endif

#if 0 // The blue light was part of the device outline, so it isn't shown either
// Blue light that blinks if there are available rematches nearby
static void CreateMatchCallBlueLightSprite(void)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    u8 spriteId = CreateSprite(&sMatchCallBlueLightSpriteTemplate, 0x10, 0x60, 4);
    gfx->blueLightSprite = &gSprites[spriteId];
    if (AreAnyTrainerRematchesNearby())
        gfx->blueLightSprite->callback = SpriteCB_BlinkingBlueLight;
    else
        gfx->blueLightSprite->invisible = TRUE;
}

static void DestroyRematchBlueLightSprite(void)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    DestroySprite(gfx->blueLightSprite);
}

static void SpriteCB_BlinkingBlueLight(struct Sprite *sprite)
{
    sprite->data[0]++;
    if (sprite->data[0] > 8)
    {
        sprite->data[0] = 0;
        sprite->invisible ^= 1;
    }
}
#endif

static void AddOptionDescriptionWindow(void)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);

    gfx->optionDescWindowId = AddWindow(&sOptionDescWindowTemplate);
    PutWindowTilemap(gfx->optionDescWindowId);
    FillWindowPixelBuffer(gfx->optionDescWindowId, PIXEL_FILL(6));
    CopyWindowToVram(gfx->optionDescWindowId, COPYWIN_FULL);
}

static void PrintCurrentOptionDescription(void)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    int menuItem = GetCurrentMenuItemId();
    const u8 *desc = sPageDescriptions[menuItem];
    u32 width = GetStringWidth(FONT_NORMAL, desc, -1);
    FillWindowPixelBuffer(gfx->optionDescWindowId, PIXEL_FILL(6));
    AddTextPrinterParameterized3(gfx->optionDescWindowId, FONT_NORMAL, (192 - width) / 2, 1, sOptionDescTextColors, 0, desc);
}

static void AddClockWindow(void)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);

    CopyPaletteIntoBufferUnfaded(sPokegearClock_Pal, BG_PLTT_ID(sClockWindowTemplate.paletteNum), PLTT_SIZE_4BPP);
    gfx->clockWindowId = AddWindow(&sClockWindowTemplate);
    PutWindowTilemap(gfx->clockWindowId);
    DrawClock();
    CopyWindowToVram(gfx->clockWindowId, COPYWIN_MAP);
    gfx->clockTaskId = CreateTask(Task_UpdateClock, 3);
}

static void DrawClockDigit(u32 windowId, u32 cell, u32 x)
{
    BlitBitmapRectToWindow(windowId, (const u8 *)sPokegearClockDigits_Gfx,
                           cell * CLOCK_CELL_SIZE, 0, CLOCK_CELL_COUNT * CLOCK_CELL_SIZE, CLOCK_CELL_SIZE,
                           x, CLOCK_DIGITS_Y, CLOCK_DIGIT_WIDTH, CLOCK_DIGIT_HEIGHT);
}

// Draws the day of the week and the time on a 12-hour clock
static void DrawClock(void)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    u32 windowId = gfx->clockWindowId;
    const u8 *dayName = gDayNames[GetDayOfWeek()]; // Also updates gLocalTime
    u32 dayX = CLOCK_DAY_X + (CLOCK_DAY_WIDTH - GetStringWidth(FONT_NORMAL, dayName, -1)) / 2;
    u32 hours = gLocalTime.hours % 12;
    u32 minutes = gLocalTime.minutes;

    gfx->clockHours = gLocalTime.hours;
    gfx->clockMinutes = gLocalTime.minutes;
    if (hours == 0)
        hours = 12;

    // The panel is redrawn to erase the previous day and time
    CopyToWindowPixelBuffer(windowId, sPokegearClockPanel_Gfx, sizeof(sPokegearClockPanel_Gfx), 0);
    AddTextPrinterParameterized3(windowId, FONT_NORMAL, dayX, CLOCK_DAY_Y, sClockDayTextColors, TEXT_SKIP_DRAW, dayName);
    DrawClockDigit(windowId, hours >= 10 ? CLOCK_CELL_0 + hours / 10 : CLOCK_CELL_BLANK, sClockDigitXPositions[0]);
    DrawClockDigit(windowId, CLOCK_CELL_0 + hours % 10, sClockDigitXPositions[1]);
    DrawClockDigit(windowId, CLOCK_CELL_0 + minutes / 10, sClockDigitXPositions[2]);
    DrawClockDigit(windowId, CLOCK_CELL_0 + minutes % 10, sClockDigitXPositions[3]);
    BlitBitmapRectToWindow(windowId, (const u8 *)sPokegearClockDigits_Gfx,
                           (gLocalTime.hours < 12 ? CLOCK_CELL_AM : CLOCK_CELL_PM) * CLOCK_CELL_SIZE, 0, CLOCK_CELL_COUNT * CLOCK_CELL_SIZE, CLOCK_CELL_SIZE,
                           CLOCK_MERIDIEM_X, CLOCK_MERIDIEM_Y, CLOCK_MERIDIEM_WIDTH, CLOCK_MERIDIEM_HEIGHT);
    CopyWindowToVram(windowId, COPYWIN_GFX);
}

#define tTimer data[0]

// Checks the time once per second, and redraws the clock when the minute changes
static void Task_UpdateClock(u8 taskId)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    s16 *data = gTasks[taskId].data;

    if (++tTimer < 60)
        return;

    tTimer = 0;
    RtcCalcLocalTime();
    if (gLocalTime.minutes != gfx->clockMinutes || gLocalTime.hours != gfx->clockHours)
        DrawClock();
}

#undef tTimer

static bool32 IsDma3ManagerBusyWithBgCopy_(void)
{
    return IsDma3ManagerBusyWithBgCopy();
}

static void CreateMovingBgDotsTask(void)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    gfx->bg3ScrollTaskId = CreateTask(Task_MoveBgDots, 2);
}

static void DestroyMovingDotsBgTask(void)
{
    struct Pokegear_MenuGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MENU_GFX);
    DestroyTask(gfx->bg3ScrollTaskId);
}

static void Task_MoveBgDots(u8 taskId)
{
    ChangeBgX(3, 0x80, BG_COORD_ADD);
}

static void VBlankCB_PokegearMainMenu(void)
{
    TransferPlttBuffer();
    LoadOam();
    ProcessSpriteCopyRequests();
    ScanlineEffect_InitHBlankDmaTransfer();
}

static void SetupPokegearMenuScanlineEffects(void)
{
    SetGpuReg(REG_OFFSET_BLDCNT, BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_LIGHTEN);
    SetGpuReg(REG_OFFSET_BLDY, 0);
    SetGpuRegBits(REG_OFFSET_DISPCNT, DISPCNT_WIN0_ON);
    SetGpuRegBits(REG_OFFSET_WININ, WININ_WIN0_ALL);
    SetGpuRegBits(REG_OFFSET_WINOUT, WINOUT_WIN01_BG_ALL | WINOUT_WIN01_OBJ);
#ifdef BUGFIX
    // BUGFIX: Use full register write instead of |=.
    // SetGpuRegBits left leftover window values from the Party screen,
    // causing partial/missing glow highlights. SetGpuReg clears them fully.
    SetGpuReg(REG_OFFSET_WIN0V, DISPLAY_HEIGHT);
#else
    SetGpuRegBits(REG_OFFSET_WIN0V, DISPLAY_HEIGHT);
#endif
    ScanlineEffect_Stop();
    SetMenuOptionGlow();
    ScanlineEffect_SetParams(sPokegearMainMenuScanlineEffectParams);
    SetVBlankCallback_(VBlankCB_PokegearMainMenu);
    CreateTask(Task_CurrentMenuOptionGlow, 3);
}

static void DestroyMenuOptionGlowTask(void)
{
    SetGpuReg(REG_OFFSET_BLDCNT, 0);
    ClearGpuRegBits(REG_OFFSET_DISPCNT, DISPCNT_WIN0_ON);
    ScanlineEffect_Stop();
    DestroyTask(FindTaskIdByFunc(Task_CurrentMenuOptionGlow));
    SetPokegearVBlankCallback();
}

static void ResetBldCnt(void)
{
    SetGpuReg(REG_OFFSET_BLDCNT, 0);
}

static void Task_CurrentMenuOptionGlow(u8 taskId)
{
    s16 *data = gTasks[taskId].data;
    data[0]++;
    if (data[0] > 0)
    {
        data[0] = 0;
        data[1] += 3;
        data[1] &= 0x7F;
        SetGpuReg(REG_OFFSET_BLDY, gSineTable[data[1]] >> 5);
    }
}

static void SetMenuOptionGlow(void)
{
    int menuType = GetPokegearMenuType();
    int cursorPos = GetPokegearCursorPos();
    //int r4 = sPokegearMenuOptionLabelGfx[menuType].deltaY * cursorPos + sPokegearMenuOptionLabelGfx[menuType].yStart - 8;
    // Top of the selected icon, which is one pixel below the top of its 64x32 sprite
    int r4 = sPokegearMenuOptionLabelGfx[menuType].deltaY * cursorPos + sPokegearMenuOptionLabelGfx[menuType].yStart - 16 + 1;
    CpuFill16(0, gScanlineEffectRegBuffers[0], DISPLAY_HEIGHT * 2);
    CpuFill16(0, gScanlineEffectRegBuffers[1], DISPLAY_HEIGHT * 2);
    //CpuFill16(RGB(16, 23, 28), &gScanlineEffectRegBuffers[0][r4], 0x20);
    //CpuFill16(RGB(16, 23, 28), &gScanlineEffectRegBuffers[1][r4], 0x20);
    // These are values for REG_WIN0H, the glow's window covers the selected icon
    CpuFill16(WIN_RANGE(0, OPTION_ICON_WIDTH), &gScanlineEffectRegBuffers[0][r4], OPTION_ICON_HEIGHT * 2);
    CpuFill16(WIN_RANGE(0, OPTION_ICON_WIDTH), &gScanlineEffectRegBuffers[1][r4], OPTION_ICON_HEIGHT * 2);
}

void ResetBldCnt_(void)
{
    ResetBldCnt();
}
