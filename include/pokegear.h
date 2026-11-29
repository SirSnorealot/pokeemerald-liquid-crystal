#ifndef GUARD_POKEGEAR_H
#define GUARD_POKEGEAR_H

#include "bg.h"
#include "main.h"
#include "pokemon_storage_system.h"

typedef u32 (*LoopedTask)(s32 state);

struct PokegearMonListItem
{
    u8 boxId;
    u8 monId;
    u16 data;
};

struct PokegearMatchCallEntry
{
    bool8 isSpecialTrainer;
    mapsec_u8_t mapSec;
    u16 headerId;
};

struct PokegearListItem
{
    union {
        struct PokegearMonListItem mon;
        struct PokegearMatchCallEntry call;
    } item;
};

typedef void (*PokegearListBufferItemFunc)(struct PokegearListItem *, u8 *);

struct PokegearListTemplate
{
    struct PokegearListItem *list;
    u16 count;
    u16 startIndex;
    u8 itemSize;
    u8 item_X;
    u8 windowWidth;
    u8 listTop;
    u8 maxShowed;
    u8 fillValue;
    u8 fontId;
    PokegearListBufferItemFunc bufferItemFunc;
    void (*iconDrawFunc)(u16 windowId, u32 listItemId, u32 baseTile);
};

struct PokegearMonList
{
    u16 listCount;
    u16 currIndex;
    struct PokegearMonListItem monData[TOTAL_BOXES_COUNT * IN_BOX_COUNT + PARTY_SIZE];
};

// Return values of LoopedTask functions.
#define LT_INC_AND_PAUSE 0
#define LT_INC_AND_CONTINUE 1
#define LT_PAUSE 2
#define LT_CONTINUE 3
#define LT_FINISH 4
#define LT_SET_STATE(newState) (newState + 5)

enum
{
    POKEGEAR_MODE_NORMAL,           // Chosen from Start menu.
    POKEGEAR_MODE_FORCE_CALL_READY, // PokéGear tutorial before calling Mr. Stone
    POKEGEAR_MODE_FORCE_CALL_EXIT,  // PokéGear tutorial after calling Mr. Stone
};

enum
{
    POKEGEAR_SUBSTRUCT_MAIN_MENU,
    POKEGEAR_SUBSTRUCT_MAIN_MENU_HANDLER,
    POKEGEAR_SUBSTRUCT_MENU_GFX,
    POKEGEAR_SUBSTRUCT_REGION_MAP_STATE,
    POKEGEAR_SUBSTRUCT_REGION_MAP_ZOOM,
    POKEGEAR_SUBSTRUCT_MATCH_CALL_MAIN,
    POKEGEAR_SUBSTRUCT_MATCH_CALL_OPEN,
    POKEGEAR_SUBSTRUCT_CONDITION_SEARCH_RESULTS,
    POKEGEAR_SUBSTRUCT_CONDITION_SEARCH_RESULTS_GFX,
    POKEGEAR_SUBSTRUCT_RIBBONS_MON_LIST,
    POKEGEAR_SUBSTRUCT_RIBBONS_MON_MENU,
    POKEGEAR_SUBSTRUCT_CONDITION_GRAPH_MENU,
    POKEGEAR_SUBSTRUCT_CONDITION_GRAPH_MENU_GFX,
    POKEGEAR_SUBSTRUCT_RIBBONS_SUMMARY_LIST,
    POKEGEAR_SUBSTRUCT_RIBBONS_SUMMARY_MENU,
    POKEGEAR_SUBSTRUCT_UNUSED,
    POKEGEAR_SUBSTRUCT_REGION_MAP,
    POKEGEAR_SUBSTRUCT_LIST,
    POKEGEAR_SUBSTRUCT_MON_LIST,
    POKEGEAR_SUBSTRUCT_COUNT,
};

enum
{
    POKEGEAR_GFX_MAIN_MENU,
    POKEGEAR_GFX_CONDITION_MENU,
    POKEGEAR_GFX_RIBBONS_MENU,
    POKEGEAR_GFX_MATCH_CALL_MENU,
    POKEGEAR_GFX_MAP_MENU_ZOOMED_OUT,
    POKEGEAR_GFX_MAP_MENU_ZOOMED_IN,
    POKEGEAR_GFX_PARTY_MENU,
    POKEGEAR_GFX_SEARCH_MENU,
    POKEGEAR_GFX_COOL_MENU,
    POKEGEAR_GFX_BEAUTY_MENU,
    POKEGEAR_GFX_CUTE_MENU,
    POKEGEAR_GFX_SMART_MENU,
    POKEGEAR_GFX_TOUGH_MENU,
    POKEGEAR_GFX_MENUS_END,
};

#define POKEGEAR_GFX_SUBMENUS_START POKEGEAR_GFX_PARTY_MENU

#define POKEGEAR_MENU_IDS_START 100000
enum
{
    POKEGEAR_MAIN_MENU = POKEGEAR_MENU_IDS_START, // The main menu where the player selects Hoenn Map/Condition/Match Call/Ribbons
    POKEGEAR_MAIN_MENU_CURSOR_ON_MAP,
    POKEGEAR_CONDITION_MENU,                     // The first Condition screen where the player selects Party or Search
    POKEGEAR_CONDITION_SEARCH_MENU,              // The Condition search menu where the player selects a search parameter
    POKEGEAR_MAIN_MENU_CURSOR_ON_MATCH_CALL,
    POKEGEAR_MAIN_MENU_CURSOR_ON_RIBBONS,
    POKEGEAR_REGION_MAP,
    POKEGEAR_CONDITION_GRAPH_PARTY,              // The Condition graph screen when Party has been selected
    POKEGEAR_CONDITION_SEARCH_RESULTS,           // The list of results from a Condition search
    POKEGEAR_CONDITION_GRAPH_SEARCH,             // The Condition graph screen when a search result has been selected
    POKEGEAR_RETURN_CONDITION_SEARCH,            // Exited the graph screen back to the list of Condition search results
    POKEGEAR_MATCH_CALL,
    POKEGEAR_RIBBONS_MON_LIST,                   // The list of Pokémon with ribbons
    POKEGEAR_RIBBONS_SUMMARY_SCREEN,             // The ribbon summary screen shown when a Pokémon has been selected
    POKEGEAR_RIBBONS_RETURN_TO_MON_LIST,         // Exited the summary screen back to the ribbon list
};

enum
{
    POKEGEAR_MENU_TYPE_DEFAULT,
    //POKEGEAR_MENU_TYPE_UNLOCK_MC,
    //POKEGEAR_MENU_TYPE_UNLOCK_MC_RIBBONS,
    POKEGEAR_MENU_TYPE_CONDITION,
    POKEGEAR_MENU_TYPE_CONDITION_SEARCH,
    POKEGEAR_MENU_TYPE_COUNT
};

// Global IDs for menu selections
// As opposed to the cursor position, which is only relative to the number of options for the current menu
enum
{
    POKEGEAR_MENUITEM_MAP,
    POKEGEAR_MENUITEM_CONDITION,
    POKEGEAR_MENUITEM_MATCH_CALL,
    POKEGEAR_MENUITEM_RIBBONS,
    POKEGEAR_MENUITEM_SWITCH_OFF,
    POKEGEAR_MENUITEM_CONDITION_PARTY,
    POKEGEAR_MENUITEM_CONDITION_SEARCH,
    POKEGEAR_MENUITEM_CONDITION_CANCEL,
    POKEGEAR_MENUITEM_CONDITION_SEARCH_COOL,
    POKEGEAR_MENUITEM_CONDITION_SEARCH_BEAUTY,
    POKEGEAR_MENUITEM_CONDITION_SEARCH_CUTE,
    POKEGEAR_MENUITEM_CONDITION_SEARCH_SMART,
    POKEGEAR_MENUITEM_CONDITION_SEARCH_TOUGH,
    POKEGEAR_MENUITEM_CONDITION_SEARCH_CANCEL,
};

// Max menu options (condition search uses 6)
#define MAX_POKEGEAR_MENUITEMS 6

enum
{
    HELPBAR_NONE,
    HELPBAR_MAP_ZOOMED_OUT,
    HELPBAR_MAP_ZOOMED_IN,
    HELPBAR_MAP_ZOOMED_OUT_CANFLY,
    HELPBAR_MAP_ZOOMED_IN_CANFLY,
    HELPBAR_CONDITION_MON_LIST,
    HELPBAR_CONDITION_MON_STATUS,
    HELPBAR_CONDITION_MARKINGS,
    HELPBAR_MC_TRAINER_LIST,
    HELPBAR_MC_CALL_MENU,
    HELPBAR_MC_CHECK_PAGE,
    HELPBAR_RIBBONS_MON_LIST,
    HELPBAR_RIBBONS_LIST,
    HELPBAR_RIBBONS_CHECK,
    HELPBAR_COUNT
};

enum
{
    MC_HEADER_MR_STONE,
    MC_HEADER_PROF_BIRCH,
    MC_HEADER_BRENDAN,
    MC_HEADER_MAY,
    MC_HEADER_WALLY,
    MC_HEADER_NORMAN,
    MC_HEADER_MOM,
    MC_HEADER_STEVEN,
    MC_HEADER_SCOTT,
    MC_HEADER_ROXANNE,
    MC_HEADER_BRAWLY,
    MC_HEADER_WATTSON,
    MC_HEADER_FLANNERY,
    MC_HEADER_WINONA,
    MC_HEADER_TATE_LIZA,
    MC_HEADER_JUAN,
    MC_HEADER_SIDNEY,
    MC_HEADER_PHOEBE,
    MC_HEADER_GLACIA,
    MC_HEADER_DRAKE,
    MC_HEADER_WALLACE,
    MC_HEADER_COUNT
};

enum
{
    MATCH_CALL_OPTION_CALL,
    MATCH_CALL_OPTION_CHECK,
    MATCH_CALL_OPTION_CANCEL,
    MATCH_CALL_OPTION_COUNT
};

enum
{
    CHECK_PAGE_STRATEGY,
    CHECK_PAGE_POKEMON,
    CHECK_PAGE_INTRO_1,
    CHECK_PAGE_INTRO_2,
    CHECK_PAGE_ENTRY_COUNT
};

#define MCFLAVOR(name) {[CHECK_PAGE_STRATEGY] = gText_MatchCall##name##_Strategy, \
                        [CHECK_PAGE_POKEMON]  = gText_MatchCall##name##_Pokemon,  \
                        [CHECK_PAGE_INTRO_1]  = gText_MatchCall##name##_Intro1,   \
                        [CHECK_PAGE_INTRO_2]  = gText_MatchCall##name##_Intro2}


// PokéGear Function IDs
// Indices into the LoopedTask tables for each of the main PokéGear features

enum RegionMapFuncIds
{
    POKEGEAR_MENU_FUNC_NONE,
    POKEGEAR_MENU_FUNC_MOVE_CURSOR,
    POKEGEAR_MENU_FUNC_OPEN_CONDITION,
    POKEGEAR_MENU_FUNC_RETURN_TO_MAIN,
    POKEGEAR_MENU_FUNC_OPEN_CONDITION_SEARCH,
    POKEGEAR_MENU_FUNC_RETURN_TO_CONDITION,
    POKEGEAR_MENU_FUNC_NO_RIBBON_WINNERS,
    POKEGEAR_MENU_FUNC_RESHOW_DESCRIPTION,
    POKEGEAR_MENU_FUNC_OPEN_FEATURE,
};

enum
{
    CONDITION_FUNC_NONE,
    CONDITION_FUNC_SLIDE_MON_IN,
    CONDITION_FUNC_RETURN,
    CONDITION_FUNC_NO_TRANSITION,
    CONDITION_FUNC_SLIDE_MON_OUT,
    CONDITION_FUNC_ADD_MARKINGS,
    CONDITION_FUNC_CLOSE_MARKINGS,
};

enum
{
    CONDITION_LOAD_MON_INFO,
    CONDITION_LOAD_GRAPH,
    CONDITION_LOAD_MON_PIC,
};

#define POKEGEAR_MENU_FUNC_EXIT  -1

enum
{
    POKEGEAR_MC_FUNC_NONE,
    POKEGEAR_MC_FUNC_DOWN,
    POKEGEAR_MC_FUNC_UP,
    POKEGEAR_MC_FUNC_PG_DOWN,
    POKEGEAR_MC_FUNC_PG_UP,
    POKEGEAR_MC_FUNC_SELECT,
    POKEGEAR_MC_FUNC_MOVE_OPTIONS_CURSOR,
    POKEGEAR_MC_FUNC_CANCEL,
    POKEGEAR_MC_FUNC_CALL_MSG,
    POKEGEAR_MC_FUNC_NEARBY_MSG,
    POKEGEAR_MC_FUNC_EXIT_CALL,
    POKEGEAR_MC_FUNC_SHOW_CHECK_PAGE,
    POKEGEAR_MC_FUNC_CHECK_PAGE_UP,
    POKEGEAR_MC_FUNC_CHECK_PAGE_DOWN,
    POKEGEAR_MC_FUNC_EXIT_CHECK_PAGE,
    POKEGEAR_MC_FUNC_EXIT
};

enum
{
    POKEGEAR_MAP_FUNC_NONE,
    POKEGEAR_MAP_FUNC_CURSOR_MOVED,
    POKEGEAR_MAP_FUNC_ZOOM_OUT,
    POKEGEAR_MAP_FUNC_ZOOM_IN,
    POKEGEAR_MAP_FUNC_EXIT,
    POKEGEAR_MAP_FUNC_FLY
};

// Modes for PokegearFadeScreen
enum {
    POKEGEAR_FADE_TO_BLACK,
    POKEGEAR_FADE_FROM_BLACK,
    POKEGEAR_FADE_TO_BLACK_ALL,
    POKEGEAR_FADE_FROM_BLACK_ALL,
};

// pokegear.c
void SetSelectedConditionSearch(u32 cursorPos);
u32 GetSelectedConditionSearch(void);

void CB2_InitPokeGear(void);
u32 CreateLoopedTask(LoopedTask loopedTask, u32 priority);
bool32 FuncIsActiveLoopedTask(LoopedTask func);
void *GetSubstructPtr(u32 index);
void FreePokegearSubstruct(u32 index);
void *AllocSubstruct(u32 index, u32 size);
void Pokegear_AllocAndLoadPalettes(const struct SpritePalette *palettes);
bool32 IsLoopedTaskActive(u32 taskId);
void SetPokegearMode(u16 mode);
u32 GetPokegearMode(void);
bool32 CanViewRibbonsMenu(void);
void SetPokegearVBlankCallback(void);
void SetVBlankCallback_(IntrCallback callback);

// pokegear_list.c
bool32 CreatePokegearList(const struct BgTemplate *bgTemplate, struct PokegearListTemplate *listTemplate, u32 tileOffset);
bool32 IsCreatePokegearListTaskActive(void);
void DestroyPokegearList(void);
u32 PokegearList_GetSelectedIndex(void);
int PokegearList_MoveCursorUp(void);
int PokegearList_MoveCursorDown(void);
int PokegearList_PageDown(void);
int PokegearList_PageUp(void);
bool32 PokegearList_IsMoveWindowTaskActive(void);
void PokegearList_ToggleVerticalArrows(bool32 invisible);
void PokegearList_DrawCurrentItemIcon(void);
void PokegearList_EraseListForCheckPage(void);
bool32 PokegearList_IsTaskActive(void);
void PrintCheckPageInfo(s16 delta);
u32 PokegearList_GetTopIndex(void);
void PokegearList_ReshowListFromCheckPage(void);

// pokegear_match_call_data.c
bool32 MatchCall_HasCheckPage(u32 idx);
u8 MatchCall_GetMapSec(u32 idx);
bool32 MatchCall_HasRematchId(u32 idx);
bool32 MatchCall_GetEnabled(u32 idx);
u32 MatchCall_GetRematchTableIdx(u32 idx);
u32 GetTrainerIdxByRematchIdx(u32 rematchIdx);
int MatchCall_GetOverrideFacilityClass(u32 idx);
void MatchCall_GetMessage(u32 idx, u8 *dest);
const u8 *MatchCall_GetOverrideFlavorText(u32 idx, u32 offset);
void MatchCall_GetNameAndDesc(u32 idx, const u8 **desc, const u8 **name);

// pokegear_main_menu.c
bool32 InitPokegearMainMenu(void);
void CopyPaletteIntoBufferUnfaded(const u16 *palette, u32 bufferOffset, u32 size);
void RunMainMenuLoopedTask(u32 state);
u32 IsActiveMenuLoopTaskActive(void);
void LoadLeftHeaderGfxForIndex(u32 menuGfxId);
void ShowLeftHeaderGfx(u32 menuGfxId, bool32 isMain, bool32 isOnRightSide);
void PokegearFadeScreen(s32 fadeType);
bool32 AreLeftHeaderSpritesMoving(void);
void InitBgTemplates(const struct BgTemplate *templates, int count);
bool32 IsPaletteFadeActive(void);
void PrintHelpBarText(u32 textId);
bool32 WaitForHelpBar(void);
void SlideMenuHeaderDown(void);
bool32 MainMenuLoopedTaskIsBusy(void);
void SetLeftHeaderSpritesInvisibility(void);
void PokegearCopyPalette(const u16 *src, const u16 *dest, int size, int a3, int a4, u16 *palette);
void FadeToBlackExceptPrimary(void);
struct Sprite *GetSpinningPokegearSprite(void);
void HideSpinningPokegearSprite(void);
void UpdateRegionMapRightHeaderTiles(u32 menuGfxId);
void HideMainOrSubMenuLeftHeader(u32 id, bool32 onRightSide);
void SlideMenuHeaderUp(void);
void PokegearFillPalette(u32 palIndex, u16 fillValue);
u32 PokegearMainMenuLoopedTaskIsActive(void);
bool32 WaitForPokegearShutdownFade(void);
void SetActiveMenuLoopTasks(void *createLoopTask, void *isLoopTaskActive); // Fix types later.
void ShutdownPokegear(void);

// pokegear_menu_handler.c
bool32 PokegearCallback_Init_MainMenuCursorOnMap(void);
bool32 PokegearCallback_Init_MainMenuCursorOnMatchCall(void);
bool32 PokegearCallback_Init_MainMenuCursorOnRibbons(void);
bool32 PokegearCallback_Init_ConditionMenu(void);
bool32 PokegearCallback_Init_ConditionSearchMenu(void);
u32 GetMenuHandlerCallback(void);
void FreeMenuHandlerSubstruct1(void);
int GetPokegearMenuType(void);
u32 GetPokegearMainMenuItems(const u8 **items);
int GetPokegearCursorPos(void);
int GetCurrentMenuItemId(void);
u16 GetHelpBarTextId(void);

// pokegear_menu_handler_gfx.c
bool32 OpenPokegearMenuInitial(void);
bool32 OpenPokegearMenuNotInitial(void);
void CreateMenuHandlerLoopedTask(s32 ltIdx);
bool32 IsMenuHandlerLoopedTaskActive(void);
void FreeMenuHandlerSubstruct2(void);
void ResetBldCnt_(void);

// pokegear_match_call_list.c
bool32 PokegearCallback_Init_MatchCall(void);
u32 GetMatchCallCallback(void);
void FreeMatchCallSubstruct1(void);
int IsMatchCallListInitFinished(void);
int GetNumberRegistered(void);
struct PokegearMatchCallEntry *GetMatchCallList(void);
mapsec_u16_t GetMatchCallMapSec(int index);
bool32 ShouldDrawRematchPokeballIcon(int index);
void ClearRematchPokeballIcon(u16 windowId, u32 tileOffset);
enum TrainerPicID GetMatchCallTrainerPic(int index);
const u8 *GetMatchCallFlavorText(int index, int checkPageEntry);
const u8 *GetMatchCallMessageText(int index, bool8 *newRematchRequest);
u16 GetMatchCallOptionCursorPos(void);
u16 GetMatchCallOptionId(int optionId);
void BufferMatchCallNameAndDesc(struct PokegearMatchCallEntry *matchCallEntry, u8 *str);
mapsec_u8_t GetMatchTableMapSectionId(int rematchIndex);
int GetIndexDeltaOfNextCheckPageDown(int index);
int GetIndexDeltaOfNextCheckPageUp(int index);
bool32 IsRematchEntryRegistered(int rematchIndex);

// pokegear_match_call_gfx.c
bool32 OpenMatchCall(void);
void CreateMatchCallLoopedTask(s32 index);
bool32 IsMatchCallLoopedTaskActive(void);
void FreeMatchCallSubstruct2(void);

// pokegear_region_map.c
u32 PokegearCallback_Init_RegionMap(void);
u32 GetRegionMapCallback(void);
bool32 OpenPokegearRegionMap(void);
void CreateRegionMapLoopedTask(s32 index);
bool32 IsRegionMapLoopedTaskActive(void);
void FreeRegionMapSubstruct1(void);
void FreeRegionMapSubstruct2(void);
void UpdateRegionMapHelpBarText(void);

// pokegear_conditions.c
bool32 PokegearCallback_Init_ConditionGraph_Party(void);
bool32 PokegearCallback_Init_ConditionGraph_Search(void);
u32 GetConditionGraphMenuCallback(void);
void FreeConditionGraphMenuSubstruct1(void);
bool32 LoadConditionGraphMenuGfx(void);
bool32 IsConditionMenuSearchMode(void);
struct ConditionGraph *GetConditionGraphPtr(void);
u16 GetConditionGraphCurrentListIndex(void);
u16 GetMonListCount(void);
u8 GetNumConditionMonSparkles(void);
bool32 LoadNextConditionMenuMonData(u8 mode);
u8 TryGetMonMarkId(void);
u8 *GetConditionMonNameText(u8 loadId);
u8 *GetConditionMonLocationText(u8 loadId);
u16 GetConditionMonDataBuffer(void);
void *GetConditionMonPicGfx(u8 loadId);
void *GetConditionMonPal(u8 loadId);

// pokegear_conditions_gfx.c
bool32 OpenConditionGraphMenu(void);
void CreateConditionGraphMenuLoopedTask(s32 id);
u32 IsConditionGraphMenuLoopedTaskActive(void);
void FreeConditionGraphMenuSubstruct2(void);
u8 GetMonMarkingsData(void);

// pokegear_conditions_search_results.c
bool32 PokegearCallback_Init_ConditionSearch(void);
bool32 PokegearCallback_Init_ReturnToMonSearchList(void);
u32 GetConditionSearchResultsCallback(void);
void FreeSearchResultSubstruct1(void);
bool32 OpenConditionSearchResults(void);
bool32 OpenConditionSearchListFromGraph(void);
void CreateSearchResultsLoopedTask(s32 idx);
bool32 IsSearchResultLoopedTaskActive(void);
void FreeSearchResultSubstruct2(void);

// pokegear_ribbons_list.c
bool32 PokegearCallback_Init_MonRibbonList(void);
bool32 PokegearCallback_Init_RibbonsMonListFromSummary(void);
u32 GetRibbonsMonListCallback(void);
void FreeRibbonsMonList(void);
bool32 OpenRibbonsMonList(void);
bool32 OpenRibbonsMonListFromRibbonsSummary(void);
void CreateRibbonsMonListLoopedTask(s32 idx);
bool32 IsRibbonsMonListLoopedTaskActive(void);
void FreeRibbonsMonMenu(void);

// pokegear_ribbons_summary.c
bool32 PokegearCallback_Init_RibbonsSummaryMenu(void);
u32 GetRibbonsSummaryMenuCallback(void);
void FreeRibbonsSummaryScreen1(void);
bool32 OpenRibbonsSummaryMenu(void);
void CreateRibbonsSummaryLoopedTask(s32 id);
u32 IsRibbonsSummaryLoopedTaskActive(void);
void FreeRibbonsSummaryScreen2(void);

#endif // GUARD_POKEGEAR_H
