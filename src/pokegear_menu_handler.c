#include "global.h"
#include "pokegear.h"
#include "event_data.h"
#include "main.h"
#include "sound.h"
#include "constants/songs.h"

struct Pokegear_Menu
{
    u16 menuType;
    s16 cursorPos;
    u16 currMenuItem;
    u16 helpBarIndex;
    u32 menuId;
    u32 (*callback)(struct Pokegear_Menu *);
    u8 mainMenuItems[MAX_POKEGEAR_MENUITEMS];
    u8 numMainMenuItems;
};

static bool32 UpdateMenuCursorPos(struct Pokegear_Menu *);
static u32 GetMenuId(struct Pokegear_Menu *);
static void SetMenuIdAndCB(struct Pokegear_Menu *, u32);
static u32 HandleCantOpenRibbonsInput(struct Pokegear_Menu *);
static u32 HandleMainMenuInputEndTutorial(struct Pokegear_Menu *);
static u32 HandleMainMenuInputTutorial(struct Pokegear_Menu *);
static u32 HandleMainMenuInput(struct Pokegear_Menu *);
static u32 (*GetMainMenuInputHandler(void))(struct Pokegear_Menu *);
static void SetMenuInputHandler(struct Pokegear_Menu *);

//static u8 GetPokegearMainMenuType(void)
//{
//    u8 menuType = POKEGEAR_MENU_TYPE_DEFAULT;
//
//    if (FlagGet(FLAG_ADDED_MATCH_CALL_TO_POKEGEAR))
//    {
//        menuType = POKEGEAR_MENU_TYPE_UNLOCK_MC;
//
//        if (FlagGet(FLAG_SYS_RIBBON_GET))
//            menuType = POKEGEAR_MENU_TYPE_UNLOCK_MC_RIBBONS;
//    }
//
//    return menuType;
//}

// Cursor falls back to the first option if cursorItem isn't unlocked
static void InitMainMenu(struct Pokegear_Menu *menu, u32 cursorItem)
{
    u32 i;

    menu->menuType = POKEGEAR_MENU_TYPE_DEFAULT;
    menu->numMainMenuItems = 0;
    if (FlagGet(FLAG_ADDED_MAP_TO_POKEGEAR))
        menu->mainMenuItems[menu->numMainMenuItems++] = POKEGEAR_MENUITEM_MAP;
    menu->mainMenuItems[menu->numMainMenuItems++] = POKEGEAR_MENUITEM_MATCH_CALL;
    if (FlagGet(FLAG_SYS_RIBBON_GET))
        menu->mainMenuItems[menu->numMainMenuItems++] = POKEGEAR_MENUITEM_RIBBONS;
    menu->mainMenuItems[menu->numMainMenuItems++] = POKEGEAR_MENUITEM_SWITCH_OFF;

    menu->cursorPos = 0;
    for (i = 0; i < menu->numMainMenuItems; i++)
    {
        if (menu->mainMenuItems[i] == cursorItem)
        {
            menu->cursorPos = i;
            break;
        }
    }
    menu->currMenuItem = menu->mainMenuItems[menu->cursorPos];
}

bool32 PokegearCallback_Init_MainMenuCursorOnMap(void)
{
    struct Pokegear_Menu *menu = AllocSubstruct(POKEGEAR_SUBSTRUCT_MAIN_MENU_HANDLER, sizeof(struct Pokegear_Menu));
    if (!menu)
        return FALSE;

    //menu->menuType = GetPokegearMainMenuType();
    //menu->cursorPos = POKEGEAR_MENUITEM_MAP;
    //menu->currMenuItem = POKEGEAR_MENUITEM_MAP;
    InitMainMenu(menu, POKEGEAR_MENUITEM_MAP);
    menu->helpBarIndex = HELPBAR_NONE;
    SetMenuInputHandler(menu);
    return TRUE;
}

bool32 PokegearCallback_Init_MainMenuCursorOnMatchCall(void)
{
    struct Pokegear_Menu *menu = AllocSubstruct(POKEGEAR_SUBSTRUCT_MAIN_MENU_HANDLER, sizeof(struct Pokegear_Menu));
    if (!menu)
        return FALSE;

    //menu->menuType = GetPokegearMainMenuType();
    //menu->cursorPos = POKEGEAR_MENUITEM_MATCH_CALL;
    //menu->currMenuItem = POKEGEAR_MENUITEM_MATCH_CALL;
    InitMainMenu(menu, POKEGEAR_MENUITEM_MATCH_CALL);
    menu->helpBarIndex = HELPBAR_NONE;
    SetMenuInputHandler(menu);
    return TRUE;
}

bool32 PokegearCallback_Init_MainMenuCursorOnRibbons(void)
{
    struct Pokegear_Menu *menu = AllocSubstruct(POKEGEAR_SUBSTRUCT_MAIN_MENU_HANDLER, sizeof(struct Pokegear_Menu));
    if (!menu)
        return FALSE;

    //menu->menuType = GetPokegearMainMenuType();
    //menu->cursorPos = POKEGEAR_MENUITEM_RIBBONS;
    //menu->currMenuItem = POKEGEAR_MENUITEM_RIBBONS;
    InitMainMenu(menu, POKEGEAR_MENUITEM_RIBBONS);
    SetMenuInputHandler(menu);
    return TRUE;
}

static void SetMenuInputHandler(struct Pokegear_Menu *menu)
{
    switch (menu->menuType)
    {
    case POKEGEAR_MENU_TYPE_DEFAULT:
    //    SetPokegearMode(POKEGEAR_MODE_NORMAL);
    //    // fallthrough
    //case POKEGEAR_MENU_TYPE_UNLOCK_MC:
    //case POKEGEAR_MENU_TYPE_UNLOCK_MC_RIBBONS:
        menu->callback = GetMainMenuInputHandler();
        break;
    }
}

static u32 (*GetMainMenuInputHandler(void))(struct Pokegear_Menu *)
{
    switch (GetPokegearMode())
    {
    default:
    case POKEGEAR_MODE_NORMAL:
        return HandleMainMenuInput;
    case POKEGEAR_MODE_FORCE_CALL_READY:
        return HandleMainMenuInputTutorial;
    case POKEGEAR_MODE_FORCE_CALL_EXIT:
        return HandleMainMenuInputEndTutorial;
    }
}

u32 GetMenuHandlerCallback(void)
{
    struct Pokegear_Menu *menu = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MAIN_MENU_HANDLER);
    return menu->callback(menu);
}

void FreeMenuHandlerSubstruct1(void)
{
    FreePokegearSubstruct(POKEGEAR_SUBSTRUCT_MAIN_MENU_HANDLER);
}

static u32 HandleMainMenuInput(struct Pokegear_Menu *menu)
{
    if (UpdateMenuCursorPos(menu))
        return POKEGEAR_MENU_FUNC_MOVE_CURSOR;

    if (JOY_NEW(A_BUTTON))
    {
        //switch (sMenuItems[menu->menuType][menu->cursorPos])
        switch (menu->mainMenuItems[menu->cursorPos])
        {
        case POKEGEAR_MENUITEM_MAP:
            menu->helpBarIndex = gSaveBlock2Ptr->regionMapZoom ? HELPBAR_MAP_ZOOMED_IN : HELPBAR_MAP_ZOOMED_OUT;
            SetMenuIdAndCB(menu, POKEGEAR_REGION_MAP);
            return POKEGEAR_MENU_FUNC_OPEN_FEATURE;
        case POKEGEAR_MENUITEM_MATCH_CALL:
            menu->helpBarIndex = HELPBAR_MC_TRAINER_LIST;
            SetMenuIdAndCB(menu, POKEGEAR_MATCH_CALL);
            return POKEGEAR_MENU_FUNC_OPEN_FEATURE;
        case POKEGEAR_MENUITEM_RIBBONS:
            if (CanViewRibbonsMenu())
            {
                menu->helpBarIndex = HELPBAR_RIBBONS_MON_LIST;
                SetMenuIdAndCB(menu, POKEGEAR_RIBBONS_MON_LIST);
                return POKEGEAR_MENU_FUNC_OPEN_FEATURE;
            }
            else
            {
                menu->callback = HandleCantOpenRibbonsInput;
                return POKEGEAR_MENU_FUNC_NO_RIBBON_WINNERS;
            }
        case POKEGEAR_MENUITEM_SWITCH_OFF:
            return POKEGEAR_MENU_FUNC_EXIT;
        }
    }

    if (JOY_NEW(B_BUTTON))
        return POKEGEAR_MENU_FUNC_EXIT;

    return POKEGEAR_MENU_FUNC_NONE;
}

// Force the player to select Match Call during the call Mr. Stone PokéGear tutorial
static u32 HandleMainMenuInputTutorial(struct Pokegear_Menu *menu)
{
    if (UpdateMenuCursorPos(menu))
        return POKEGEAR_MENU_FUNC_MOVE_CURSOR;

    if (JOY_NEW(A_BUTTON))
    {
        //if (sMenuItems[menu->menuType][menu->cursorPos] == POKEGEAR_MENUITEM_MATCH_CALL)
        if (menu->mainMenuItems[menu->cursorPos] == POKEGEAR_MENUITEM_MATCH_CALL)
        {
            menu->helpBarIndex = HELPBAR_MC_TRAINER_LIST;
            SetMenuIdAndCB(menu, POKEGEAR_MATCH_CALL);
            return POKEGEAR_MENU_FUNC_OPEN_FEATURE;
        }
        else
        {
            PlaySE(SE_FAILURE);
            return POKEGEAR_MENU_FUNC_NONE;
        }
    }

    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_FAILURE);
        return POKEGEAR_MENU_FUNC_NONE;
    }

    return POKEGEAR_MENU_FUNC_NONE;
}

// After calling Mr. Stone during the PokéGear tutorial, force player to exit or use Match Call again
static u32 HandleMainMenuInputEndTutorial(struct Pokegear_Menu *menu)
{
    if (UpdateMenuCursorPos(menu))
        return POKEGEAR_MENU_FUNC_MOVE_CURSOR;

    if (JOY_NEW(A_BUTTON))
    {
        //u32 menuItem = sMenuItems[menu->menuType][menu->cursorPos];
        u32 menuItem = menu->mainMenuItems[menu->cursorPos];
        if (menuItem != POKEGEAR_MENUITEM_MATCH_CALL && menuItem != POKEGEAR_MENUITEM_SWITCH_OFF)
        {
            PlaySE(SE_FAILURE);
            return POKEGEAR_MENU_FUNC_NONE;
        }
        else if (menuItem == POKEGEAR_MENUITEM_MATCH_CALL)
        {
            menu->helpBarIndex = HELPBAR_MC_TRAINER_LIST;
            SetMenuIdAndCB(menu, POKEGEAR_MATCH_CALL);
            return POKEGEAR_MENU_FUNC_OPEN_FEATURE;
        }
        else
        {
            return -1;
        }
    }
    else if (JOY_NEW(B_BUTTON))
    {
        return -1;
    }
    return POKEGEAR_MENU_FUNC_NONE;
}

// Handles input after selecting Ribbons when there are no ribbon winners left
// Selecting it again just reprints the Ribbon description to replace the "No Ribbon winners" message
static u32 HandleCantOpenRibbonsInput(struct Pokegear_Menu *menu)
{
    if (UpdateMenuCursorPos(menu))
    {
        menu->callback = GetMainMenuInputHandler();
        return POKEGEAR_MENU_FUNC_MOVE_CURSOR;
    }

    if (JOY_NEW(A_BUTTON | B_BUTTON))
    {
        menu->callback = GetMainMenuInputHandler();
        return POKEGEAR_MENU_FUNC_RESHOW_DESCRIPTION;
    }

    return POKEGEAR_MENU_FUNC_NONE;
}

static void SetMenuIdAndCB(struct Pokegear_Menu *menu, u32 menuId)
{
    menu->menuId = menuId;
    menu->callback = GetMenuId;
}

static u32 GetMenuId(struct Pokegear_Menu *menu)
{
    return menu->menuId;
}

static bool32 UpdateMenuCursorPos(struct Pokegear_Menu *menu)
{
    const u8 *items = menu->mainMenuItems;
    s32 lastCursorPos = menu->numMainMenuItems - 1;

    if (JOY_NEW(DPAD_UP))
    {
        if (--menu->cursorPos < 0)
            //menu->cursorPos = sLastCursorPositions[menu->menuType];
            menu->cursorPos = lastCursorPos;

        //menu->currMenuItem = sMenuItems[menu->menuType][menu->cursorPos];
        menu->currMenuItem = items[menu->cursorPos];
        return TRUE;
    }
    else if (JOY_NEW(DPAD_DOWN))
    {
        menu->cursorPos++;
        //if (menu->cursorPos > sLastCursorPositions[menu->menuType])
        if (menu->cursorPos > lastCursorPos)
            menu->cursorPos = 0;

        //menu->currMenuItem = sMenuItems[menu->menuType][menu->cursorPos];
        menu->currMenuItem = items[menu->cursorPos];
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}

int GetPokegearMenuType(void)
{
    struct Pokegear_Menu *menu = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MAIN_MENU_HANDLER);
    return menu->menuType;
}

// Returns the number of main menu options
u32 GetPokegearMainMenuItems(const u8 **items)
{
    struct Pokegear_Menu *menu = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MAIN_MENU_HANDLER);
    *items = menu->mainMenuItems;
    return menu->numMainMenuItems;
}

// Position of cursor relative to number of current menu options
int GetPokegearCursorPos(void)
{
    struct Pokegear_Menu *menu = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MAIN_MENU_HANDLER);
    return menu->cursorPos;
}

// ID of menu item the cursor is currently on
int GetCurrentMenuItemId(void)
{
    struct Pokegear_Menu *menu = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MAIN_MENU_HANDLER);
    return menu->currMenuItem;
}

u16 GetHelpBarTextId(void)
{
    struct Pokegear_Menu *menu = GetSubstructPtr(POKEGEAR_SUBSTRUCT_MAIN_MENU_HANDLER);
    return menu->helpBarIndex;
}
