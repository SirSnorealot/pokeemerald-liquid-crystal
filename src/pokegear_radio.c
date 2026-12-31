#include "global.h"
#include "bg.h"
#include "menu.h"
#include "palette.h"
#include "window.h"
#include "text.h"
#include "sound.h"
#include "graphics.h"
#include "pokegear.h"
#include "constants/songs.h"

// Placeholder page for the PokéGear's Radio.
// It shows a message over the main menu's backgrounds until B is pressed.

struct Pokegear_RadioMenu
{
    u32 (*callback)(struct Pokegear_RadioMenu *);
};

struct Pokegear_RadioGfx
{
    u32 loopTaskId;
    u16 windowId;
    u8 ALIGNED(2) tilemapBuffer[BG_SCREEN_SIZE];
};

static u32 HandleRadioInput(struct Pokegear_RadioMenu *);
static u32 GetExitRadioMenuId(struct Pokegear_RadioMenu *);
static u32 LoopedTask_OpenRadio(s32);
static u32 LoopedTask_ExitRadio(s32);

static const LoopedTask sRadioLoopTaskFuncs[] =
{
    [POKEGEAR_RADIO_FUNC_NONE] = NULL,
    [POKEGEAR_RADIO_FUNC_EXIT] = LoopedTask_ExitRadio,
};

static const struct WindowTemplate sRadioMessageWindowTemplate =
{
    .bg = 1,
    .tilemapLeft = 3,
    .tilemapTop = 8,
    .width = 24,
    .height = 2,
    .paletteNum = 1,
    .baseBlock = 1
};

static const u8 sText_RadioPlaceholder[] = _("The RADIO isn't available yet.");

// Same text and shadow colors as the main menu's option description, without its background
static const u8 sRadioMessageTextColors[] = {TEXT_COLOR_TRANSPARENT, TEXT_COLOR_BLUE, TEXT_COLOR_LIGHT_GREEN};

bool32 PokegearCallback_Init_Radio(void)
{
    struct Pokegear_RadioMenu *state = AllocSubstruct(POKEGEAR_SUBSTRUCT_RADIO_STATE, sizeof(struct Pokegear_RadioMenu));
    if (!state)
        return FALSE;

    state->callback = HandleRadioInput;
    return TRUE;
}

u32 GetRadioCallback(void)
{
    struct Pokegear_RadioMenu *state = GetSubstructPtr(POKEGEAR_SUBSTRUCT_RADIO_STATE);
    return state->callback(state);
}

void FreeRadioSubstruct1(void)
{
    FreePokegearSubstruct(POKEGEAR_SUBSTRUCT_RADIO_STATE);
}

static u32 HandleRadioInput(struct Pokegear_RadioMenu *state)
{
    if (JOY_NEW(B_BUTTON))
    {
        state->callback = GetExitRadioMenuId;
        return POKEGEAR_RADIO_FUNC_EXIT;
    }

    return POKEGEAR_RADIO_FUNC_NONE;
}

static u32 GetExitRadioMenuId(struct Pokegear_RadioMenu *state)
{
    return POKEGEAR_MAIN_MENU_CURSOR_ON_RADIO;
}

bool32 OpenPokegearRadio(void)
{
    struct Pokegear_RadioGfx *gfx = AllocSubstruct(POKEGEAR_SUBSTRUCT_RADIO_GFX, sizeof(struct Pokegear_RadioGfx));
    if (!gfx)
        return FALSE;

    gfx->loopTaskId = CreateLoopedTask(LoopedTask_OpenRadio, 1);
    return TRUE;
}

void CreateRadioLoopedTask(s32 index)
{
    struct Pokegear_RadioGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_RADIO_GFX);
    gfx->loopTaskId = CreateLoopedTask(sRadioLoopTaskFuncs[index], 1);
}

bool32 IsRadioLoopedTaskActive(void)
{
    struct Pokegear_RadioGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_RADIO_GFX);
    return IsLoopedTaskActive(gfx->loopTaskId);
}

void FreeRadioSubstruct2(void)
{
    struct Pokegear_RadioGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_RADIO_GFX);
    RemoveWindow(gfx->windowId);
    FreePokegearSubstruct(POKEGEAR_SUBSTRUCT_RADIO_GFX);
}

static u32 LoopedTask_OpenRadio(s32 state)
{
    struct Pokegear_RadioGfx *gfx = GetSubstructPtr(POKEGEAR_SUBSTRUCT_RADIO_GFX);
    u32 x;

    switch (state)
    {
    case 0:
        // The screen is black at this point. The main menu's device outline (BG 2) and dots (BG 3)
        // are kept, and BG 1 is cleared for the message. BG 1 needs a new tilemap buffer, since the
        // one it had belonged to the main menu.
        HideBg(1);
        BgDmaFill(1, PIXEL_FILL(0), 0, 1);
        SetBgTilemapBuffer(1, gfx->tilemapBuffer);
        gfx->windowId = AddWindow(&sRadioMessageWindowTemplate);
        FillBgTilemapBufferRect_Palette0(1, 0, 0, 0, 32, 32);
        CopyPaletteIntoBufferUnfaded(gPokegearMessageBox_Pal, BG_PLTT_ID(sRadioMessageWindowTemplate.paletteNum), PLTT_SIZE_4BPP);
        FillWindowPixelBuffer(gfx->windowId, PIXEL_FILL(0));
        x = (sRadioMessageWindowTemplate.width * 8 - GetStringWidth(FONT_NORMAL, sText_RadioPlaceholder, -1)) / 2;
        AddTextPrinterParameterized3(gfx->windowId, FONT_NORMAL, x, 1, sRadioMessageTextColors, TEXT_SKIP_DRAW, sText_RadioPlaceholder);
        PutWindowTilemap(gfx->windowId);
        CopyWindowToVram(gfx->windowId, COPYWIN_FULL);
        return LT_INC_AND_PAUSE;
    case 1:
        if (IsDma3ManagerBusyWithBgCopy())
            return LT_PAUSE;

        ShowBg(1);
        PokegearFadeScreen(POKEGEAR_FADE_FROM_BLACK);
        return LT_INC_AND_PAUSE;
    case 2:
        // Also wait for the header to finish sliding up
        if (IsPaletteFadeActive() || MainMenuLoopedTaskIsBusy())
            return LT_PAUSE;
        break;
    }

    return LT_FINISH;
}

static u32 LoopedTask_ExitRadio(s32 state)
{
    switch (state)
    {
    case 0:
        PlaySE(SE_SELECT);
        PokegearFadeScreen(POKEGEAR_FADE_TO_BLACK);
        return LT_INC_AND_PAUSE;
    case 1:
        if (IsPaletteFadeActive())
            return LT_PAUSE;

        SlideMenuHeaderDown();
        return LT_INC_AND_PAUSE;
    case 2:
        if (MainMenuLoopedTaskIsBusy())
            return LT_PAUSE;

        HideBg(1);
        HideBg(2);
        HideBg(3);
        return LT_INC_AND_PAUSE;
    }

    return LT_FINISH;
}
