#include "global.h"
#include "malloc.h"
#include "task.h"
#include "main.h"
#include "overworld.h"
#include "field_weather.h"
#include "palette.h"
#include "pokemon_storage_system.h"
#include "pokegear.h"

#define LOOPED_TASK_DECODE_STATE(action) (action - 5)

#define LOOPED_TASK_ID(primary, secondary) (((secondary) << 16) |(primary))
#define LOOPED_TASK_PRIMARY_ID(taskId) (taskId & 0xFFFF)
#define LOOPED_TASK_SECONDARY_ID(taskId) (taskId >> 16)

struct PokegearResources
{
    u32 (*currentMenuCb1)(void);
    u32 currentMenuIndex;
    u16 mode;
    u16 conditionSearchId;
    bool32 hasAnyRibbons;
    void *substructPtrs[POKEGEAR_SUBSTRUCT_COUNT];
};

struct PokegearCallbacks
{
    bool32 (*init)(void);
    u32 (*callback)(void);
    bool32 (*open)(void);
    void (*createLoopTask)(s32);
    bool32 (*isLoopTaskActive)(void);
    void (*free1)(void);
    void (*free2)(void);
};

static u32 GetCurrentMenuCB(void);
static u32 IsActiveMenuLoopTaskActive_(void);
static bool32 SetActivePokegearMenu(u32);
static bool32 AnyMonHasRibbon(void);
static void InitPokegearResources(struct PokegearResources *);
static void InitKeys_(void);
static void FreePokegearResources(void);
static void VBlankCB_Pokegear(void);
static void CB2_Pokegear(void);
static void Task_RunLoopedTask_LinkMode(u8);
static void Task_RunLoopedTask(u8);
static void Task_Pokegear(u8);
static void CB2_InitPokegearForTutorial(void);

const struct PokegearCallbacks PokegearMenuCallbacks[15] =
{
    [POKEGEAR_MAIN_MENU - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_MainMenuCursorOnMap,
        .callback = GetMenuHandlerCallback,
        .open = OpenPokegearMenuInitial,
        .createLoopTask = CreateMenuHandlerLoopedTask,
        .isLoopTaskActive = IsMenuHandlerLoopedTaskActive,
        .free1 = FreeMenuHandlerSubstruct1,
        .free2 = FreeMenuHandlerSubstruct2,
    },
    [POKEGEAR_MAIN_MENU_CURSOR_ON_MAP - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_MainMenuCursorOnMap,
        .callback = GetMenuHandlerCallback,
        .open = OpenPokegearMenuNotInitial,
        .createLoopTask = CreateMenuHandlerLoopedTask,
        .isLoopTaskActive = IsMenuHandlerLoopedTaskActive,
        .free1 = FreeMenuHandlerSubstruct1,
        .free2 = FreeMenuHandlerSubstruct2,
    },
    [POKEGEAR_CONDITION_MENU - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_ConditionMenu,
        .callback = GetMenuHandlerCallback,
        .open = OpenPokegearMenuNotInitial,
        .createLoopTask = CreateMenuHandlerLoopedTask,
        .isLoopTaskActive = IsMenuHandlerLoopedTaskActive,
        .free1 = FreeMenuHandlerSubstruct1,
        .free2 = FreeMenuHandlerSubstruct2,
    },
    [POKEGEAR_CONDITION_SEARCH_MENU - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_ConditionSearchMenu,
        .callback = GetMenuHandlerCallback,
        .open = OpenPokegearMenuNotInitial,
        .createLoopTask = CreateMenuHandlerLoopedTask,
        .isLoopTaskActive = IsMenuHandlerLoopedTaskActive,
        .free1 = FreeMenuHandlerSubstruct1,
        .free2 = FreeMenuHandlerSubstruct2,
    },
    [POKEGEAR_MAIN_MENU_CURSOR_ON_MATCH_CALL - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_MainMenuCursorOnMatchCall,
        .callback = GetMenuHandlerCallback,
        .open = OpenPokegearMenuNotInitial,
        .createLoopTask = CreateMenuHandlerLoopedTask,
        .isLoopTaskActive = IsMenuHandlerLoopedTaskActive,
        .free1 = FreeMenuHandlerSubstruct1,
        .free2 = FreeMenuHandlerSubstruct2,
    },
    [POKEGEAR_MAIN_MENU_CURSOR_ON_RIBBONS - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_MainMenuCursorOnRibbons,
        .callback = GetMenuHandlerCallback,
        .open = OpenPokegearMenuNotInitial,
        .createLoopTask = CreateMenuHandlerLoopedTask,
        .isLoopTaskActive = IsMenuHandlerLoopedTaskActive,
        .free1 = FreeMenuHandlerSubstruct1,
        .free2 = FreeMenuHandlerSubstruct2,
    },
    [POKEGEAR_REGION_MAP - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_RegionMap,
        .callback = GetRegionMapCallback,
        .open = OpenPokegearRegionMap,
        .createLoopTask = CreateRegionMapLoopedTask,
        .isLoopTaskActive = IsRegionMapLoopedTaskActive,
        .free1 = FreeRegionMapSubstruct1,
        .free2 = FreeRegionMapSubstruct2,
    },
    [POKEGEAR_CONDITION_GRAPH_PARTY - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_ConditionGraph_Party,
        .callback = GetConditionGraphMenuCallback,
        .open = OpenConditionGraphMenu,
        .createLoopTask = CreateConditionGraphMenuLoopedTask,
        .isLoopTaskActive = IsConditionGraphMenuLoopedTaskActive,
        .free1 = FreeConditionGraphMenuSubstruct1,
        .free2 = FreeConditionGraphMenuSubstruct2,
    },
    [POKEGEAR_CONDITION_SEARCH_RESULTS - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_ConditionSearch,
        .callback = GetConditionSearchResultsCallback,
        .open = OpenConditionSearchResults,
        .createLoopTask = CreateSearchResultsLoopedTask,
        .isLoopTaskActive = IsSearchResultLoopedTaskActive,
        .free1 = FreeSearchResultSubstruct1,
        .free2 = FreeSearchResultSubstruct2,
    },
    [POKEGEAR_CONDITION_GRAPH_SEARCH - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_ConditionGraph_Search,
        .callback = GetConditionGraphMenuCallback,
        .open = OpenConditionGraphMenu,
        .createLoopTask = CreateConditionGraphMenuLoopedTask,
        .isLoopTaskActive = IsConditionGraphMenuLoopedTaskActive,
        .free1 = FreeConditionGraphMenuSubstruct1,
        .free2 = FreeConditionGraphMenuSubstruct2,
    },
    [POKEGEAR_RETURN_CONDITION_SEARCH - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_ReturnToMonSearchList,
        .callback = GetConditionSearchResultsCallback,
        .open = OpenConditionSearchListFromGraph,
        .createLoopTask = CreateSearchResultsLoopedTask,
        .isLoopTaskActive = IsSearchResultLoopedTaskActive,
        .free1 = FreeSearchResultSubstruct1,
        .free2 = FreeSearchResultSubstruct2,
    },
    [POKEGEAR_MATCH_CALL - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_MatchCall,
        .callback = GetMatchCallCallback,
        .open = OpenMatchCall,
        .createLoopTask = CreateMatchCallLoopedTask,
        .isLoopTaskActive = IsMatchCallLoopedTaskActive,
        .free1 = FreeMatchCallSubstruct1,
        .free2 = FreeMatchCallSubstruct2,
    },
    [POKEGEAR_RIBBONS_MON_LIST - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_MonRibbonList,
        .callback = GetRibbonsMonListCallback,
        .open = OpenRibbonsMonList,
        .createLoopTask = CreateRibbonsMonListLoopedTask,
        .isLoopTaskActive = IsRibbonsMonListLoopedTaskActive,
        .free1 = FreeRibbonsMonList,
        .free2 = FreeRibbonsMonMenu,
    },
    [POKEGEAR_RIBBONS_SUMMARY_SCREEN - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_RibbonsSummaryMenu,
        .callback = GetRibbonsSummaryMenuCallback,
        .open = OpenRibbonsSummaryMenu,
        .createLoopTask = CreateRibbonsSummaryLoopedTask,
        .isLoopTaskActive = IsRibbonsSummaryLoopedTaskActive,
        .free1 = FreeRibbonsSummaryScreen1,
        .free2 = FreeRibbonsSummaryScreen2,
    },
    [POKEGEAR_RIBBONS_RETURN_TO_MON_LIST - POKEGEAR_MENU_IDS_START] =
    {
        .init = PokegearCallback_Init_RibbonsMonListFromSummary,
        .callback = GetRibbonsMonListCallback,
        .open = OpenRibbonsMonListFromRibbonsSummary,
        .createLoopTask = CreateRibbonsMonListLoopedTask,
        .isLoopTaskActive = IsRibbonsMonListLoopedTaskActive,
        .free1 = FreeRibbonsMonList,
        .free2 = FreeRibbonsMonMenu,
    },
};

EWRAM_DATA u8 gNextLoopedTaskId = 0;
EWRAM_DATA struct PokegearResources *gPokegearResources = NULL;

// code
u32 CreateLoopedTask(LoopedTask loopedTask, u32 priority)
{
    u16 taskId;

    if (!IsOverworldLinkActive())
        taskId = CreateTask(Task_RunLoopedTask, priority);
    else
        taskId = CreateTask(Task_RunLoopedTask_LinkMode, priority);

    SetWordTaskArg(taskId, 1, (u32)loopedTask);

    gTasks[taskId].data[3] = gNextLoopedTaskId;
    return LOOPED_TASK_ID(taskId, gNextLoopedTaskId++);
}

bool32 IsLoopedTaskActive(u32 taskId)
{
    u32 primaryId = LOOPED_TASK_PRIMARY_ID(taskId);
    u32 secondaryId = LOOPED_TASK_SECONDARY_ID(taskId);

    if (gTasks[primaryId].isActive
        && (gTasks[primaryId].func == Task_RunLoopedTask || gTasks[primaryId].func == Task_RunLoopedTask_LinkMode)
        && gTasks[primaryId].data[3] == secondaryId)
        return TRUE;
    else
        return FALSE;
}

bool32 FuncIsActiveLoopedTask(LoopedTask func)
{
    int i;
    for (i = 0; i < NUM_TASKS; i++)
    {
        if (gTasks[i].isActive
            && (gTasks[i].func == Task_RunLoopedTask || gTasks[i].func == Task_RunLoopedTask_LinkMode)
            && (LoopedTask)GetWordTaskArg(i, 1) == func)
            return TRUE;
    }
    return FALSE;
}

static void Task_RunLoopedTask(u8 taskId)
{
    LoopedTask loopedTask = (LoopedTask)GetWordTaskArg(taskId, 1);
    s16 *state = &gTasks[taskId].data[0];
    bool32 exitLoop = FALSE;

    while (!exitLoop)
    {
        u32 action = loopedTask(*state);
        switch (action)
        {
        case LT_INC_AND_CONTINUE:
            (*state)++;
            break;
        case LT_INC_AND_PAUSE:
            (*state)++;
            return;
        case LT_FINISH:
            DestroyTask(taskId);
            return;
        // case LT_SET_STATE:
        default:
            *state = LOOPED_TASK_DECODE_STATE(action);
            break;
        case LT_CONTINUE:
            break;
        case LT_PAUSE:
            return;
        }
    }
}

// Every "Continue" action pauses instead.
static void Task_RunLoopedTask_LinkMode(u8 taskId)
{
    LoopedTask task;
    s16 *state;
    u32 action;

    if (Overworld_IsRecvQueueAtMax())
        return;

    task = (LoopedTask)GetWordTaskArg(taskId, 1);
    state = &gTasks[taskId].data[0];
    action = task(*state);
    switch (action)
    {
    case LT_INC_AND_PAUSE:
    case LT_INC_AND_CONTINUE:
        (*state)++;
        break;
    case LT_FINISH:
        DestroyTask(taskId);
        break;
    // case: LT_SET_STATE:
    default:
        *state = LOOPED_TASK_DECODE_STATE(action);
        break;
    case LT_PAUSE:
    case LT_CONTINUE:
        break;
    }
}

void CB2_InitPokeGear(void)
{
    gPokegearResources = Alloc(sizeof(*gPokegearResources));
    if (gPokegearResources == NULL)
    {
        SetMainCallback2(CB2_ReturnToFieldWithOpenMenu);
    }
    else
    {
        InitPokegearResources(gPokegearResources);
        ResetTasks();
        SetVBlankCallback(NULL);
        CreateTask(Task_Pokegear, 0);
        SetMainCallback2(CB2_Pokegear);
        SetVBlankCallback(VBlankCB_Pokegear);
    }
}

void OpenPokegearForTutorial(void)
{
    SetMainCallback2(CB2_InitPokegearForTutorial);
    FadeScreen(FADE_TO_BLACK, 0);
}

static void CB2_InitPokegearForTutorial(void)
{
    UpdatePaletteFade();
    if (gPaletteFade.active)
        return;

    gPokegearResources = Alloc(sizeof(*gPokegearResources));
    if (gPokegearResources == NULL)
    {
        SetMainCallback2(CB2_ReturnToFieldContinueScriptPlayMapMusic);
    }
    else
    {
        InitPokegearResources(gPokegearResources);
        gPokegearResources->mode = POKEGEAR_MODE_FORCE_CALL_READY;
        ResetTasks();
        ResetSpriteData();
        FreeAllSpritePalettes();
        SetVBlankCallback(NULL);
        CreateTask(Task_Pokegear, 0);
        SetMainCallback2(CB2_Pokegear);
        SetVBlankCallback(VBlankCB_Pokegear);
    }
}

static void FreePokegearResources(void)
{
    int i;

    for (i = 0; i < POKEGEAR_SUBSTRUCT_COUNT; i++)
        FreePokegearSubstruct(i);

    FREE_AND_SET_NULL(gPokegearResources);
    InitKeys();
}

static void InitPokegearResources(struct PokegearResources *resources)
{
    int i;

    for (i = 0; i < POKEGEAR_SUBSTRUCT_COUNT; i++)
        resources->substructPtrs[i] = NULL;

    resources->mode = POKEGEAR_MODE_NORMAL;
    resources->currentMenuIndex = 0;
    resources->hasAnyRibbons = AnyMonHasRibbon();
    resources->currentMenuCb1 = NULL;
}

static bool32 AnyMonHasRibbon(void)
{
    int i, j;

    for (i = 0; i < PARTY_SIZE; i++)
    {
        if (GetMonData(&gParties[B_TRAINER_PLAYER][i],  MON_DATA_SANITY_HAS_SPECIES)
            && !GetMonData(&gParties[B_TRAINER_PLAYER][i], MON_DATA_SANITY_IS_EGG)
            && GetMonData(&gParties[B_TRAINER_PLAYER][i], MON_DATA_RIBBON_COUNT) != 0)
        {
            return TRUE;
        }
    }

    for (j = 0; j < TOTAL_BOXES_COUNT; j++)
    {
        for (i = 0; i < IN_BOX_COUNT; i++)
        {
            if (CheckBoxMonSanityAt(j, i)
                && GetBoxMonDataAt(j, i, MON_DATA_RIBBON_COUNT) != 0)
            {
                return TRUE;
            }
        }
    }

    return FALSE;
}

static void CB2_Pokegear(void)
{
    RunTasks();
    AnimateSprites();
    BuildOamBuffer();
    UpdatePaletteFade();
}

static void VBlankCB_Pokegear(void)
{
    TransferPlttBuffer();
    LoadOam();
    ProcessSpriteCopyRequests();
}

#define tState data[0]

static void Task_Pokegear(u8 taskId)
{
    u32 menuId;
    s16 *data = gTasks[taskId].data;

    switch (tState)
    {
    case 0:
        InitPokegearMainMenu();
        tState = 1;
        break;
    case 1:
        // Wait for LoopedTask_InitPokegearMenu to finish
        if (PokegearMainMenuLoopedTaskIsActive())
            break;
        SetActivePokegearMenu(POKEGEAR_MAIN_MENU);
        tState = 4;
        break;
    case 2:
        if (IsActiveMenuLoopTaskActive())
            break;
        tState = 3;
        [[fallthrough]];
    case 3:
        menuId = GetCurrentMenuCB();
        if (menuId == POKEGEAR_MENU_FUNC_EXIT)
        {
            ShutdownPokegear();
            tState = 5;
        }
        else if (menuId >= POKEGEAR_MENU_IDS_START)
        {
            PokegearMenuCallbacks[gPokegearResources->currentMenuIndex].free2();
            PokegearMenuCallbacks[gPokegearResources->currentMenuIndex].free1();
            if (SetActivePokegearMenu(menuId))
            {
                tState = 4;
            }
            else
            {
                ShutdownPokegear();
                tState = 5;
            }
        }
        else if (menuId != 0)
        {
            RunMainMenuLoopedTask(menuId);
            if (IsActiveMenuLoopTaskActive())
                tState = 2;
        }
        break;
    case 4:
        if (!IsActiveMenuLoopTaskActive_())
            tState = 3;
        break;
    case 5:
        if (!WaitForPokegearShutdownFade())
        {
            bool32 calledFromScript = (gPokegearResources->mode != POKEGEAR_MODE_NORMAL);

            FreeMenuHandlerSubstruct1();
            FreePokegearResources();
            if (calledFromScript)
                SetMainCallback2(CB2_ReturnToFieldContinueScriptPlayMapMusic);
            else
                SetMainCallback2(CB2_ReturnToFieldWithOpenMenu);
        }
        break;
    }
}

#undef tState

static bool32 SetActivePokegearMenu(u32 menuId)
{
    u32 index = menuId - POKEGEAR_MENU_IDS_START;

    InitKeys_();
    if (!PokegearMenuCallbacks[index].init())
        return FALSE;
    if (!PokegearMenuCallbacks[index].open())
        return FALSE;

    SetActiveMenuLoopTasks(PokegearMenuCallbacks[index].createLoopTask, PokegearMenuCallbacks[index].isLoopTaskActive);
    gPokegearResources->currentMenuCb1 = PokegearMenuCallbacks[index].callback;
    gPokegearResources->currentMenuIndex = index;
    return TRUE;
}

static u32 IsActiveMenuLoopTaskActive_(void)
{
    return IsActiveMenuLoopTaskActive();
}

static u32 GetCurrentMenuCB(void)
{
    return gPokegearResources->currentMenuCb1();
}

static void InitKeys_(void)
{
    InitKeys();
}

void SetVBlankCallback_(IntrCallback callback)
{
    SetVBlankCallback(callback);
}

void SetPokegearVBlankCallback(void)
{
    SetVBlankCallback(VBlankCB_Pokegear);
}

void *AllocSubstruct(u32 index, u32 size)
{
    gPokegearResources->substructPtrs[index] = Alloc(size);
    return gPokegearResources->substructPtrs[index];
}

void *GetSubstructPtr(u32 index)
{
    return gPokegearResources->substructPtrs[index];
}

void FreePokegearSubstruct(u32 index)
{
    TRY_FREE_AND_SET_NULL(gPokegearResources->substructPtrs[index]);
}

u32 GetPokegearMode(void)
{
    return gPokegearResources->mode;
}

void SetPokegearMode(u16 mode)
{
    gPokegearResources->mode = mode;
}

void SetSelectedConditionSearch(u32 cursorPos)
{
    u32 searchId = cursorPos;

    if (searchId > POKEGEAR_MENUITEM_CONDITION_SEARCH_TOUGH - POKEGEAR_MENUITEM_CONDITION_SEARCH_COOL)
        searchId = 0;
    gPokegearResources->conditionSearchId = searchId;
}

u32 GetSelectedConditionSearch(void)
{
    return gPokegearResources->conditionSearchId;
}

bool32 CanViewRibbonsMenu(void)
{
    return gPokegearResources->hasAnyRibbons;
}
