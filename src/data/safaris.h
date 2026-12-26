static const struct SafariData sSafariZones[SAFARI_EVENT_COUNT] = {
    [SAFARI_EVENT_NONE] = {0},
    [SAFARI_EVENT_HOENN] = {
        .actions = SAFARI_ACTIONS_RSE,
        .startingBalls = 30,
        .startingSteps = 500,
        .catchMultiplier = 150,
        // TODO(LC): MAP_ROUTE121_SAFARI_ZONE_ENTRANCE removed with Hoenn maps
        .exitWarp = {
            .mapGroup = MAP_GROUP(MAP_DYNAMIC),
            .mapNum = MAP_NUM(MAP_DYNAMIC),
            .warpId = WARP_ID_NONE,
            .x = 2,
            .y = 5
        }
    },
    [SAFARI_EVENT_KANTO] = {
        .actions = SAFARI_ACTIONS_FRLG,
        .startingBalls = 30,
        .startingSteps = 600,
        .catchMultiplier = 150,
        // TODO(LC): MAP_FUCHSIA_CITY_SAFARI_ZONE_ENTRANCE removed with FRLG maps
        .exitWarp = {
            .mapGroup = MAP_GROUP(MAP_DYNAMIC),
            .mapNum = MAP_NUM(MAP_DYNAMIC),
            .warpId = WARP_ID_NONE,
            .x = 4,
            .y = 1
        }
    },
};
