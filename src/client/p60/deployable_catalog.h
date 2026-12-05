#pragma once
#include "blueprint_core.h"
#include <array>
// Generated from the installed C2-U1 client assets; see deployable-evidence.json.
// Exact allowlist only. No corpse, dropped item, world loot barrel or attachment prefabs.
namespace deployable_catalog {
enum class Kind {ToolCupboard,Furnace,Workbench,LargeBox,SmallBox,Barrel};
struct Definition {const char* path;std::uint32_t prefabId;Kind kind;const char* label;blueprint::Vec3 center,extent;};
inline constexpr std::array<Definition,44> definitions{{
    {"assets/prefabs/deployable/cookingworkbench/cookingworkbench.deployed.prefab",1604022909u,Kind::Workbench,"Workbench",{0.080555439,0.9684892893,-0.117928952},{1.212665081,0.9739812613,0.6631504297}},
    {"assets/prefabs/deployable/furnace.large/furnace.large.prefab",1374462671u,Kind::Furnace,"Furnace",{0,2,2.384185791e-07},{2.160879135,4,2.162953615}},
    {"assets/prefabs/deployable/furnace.large/skins/industrial_large_furnace/industrial.furnace.large.prefab",480290137u,Kind::Furnace,"Furnace",{0,2,2.384185791e-07},{2.160879135,4,2.162953615}},
    {"assets/prefabs/deployable/furnace/furnace.prefab",2931042549u,Kind::Furnace,"Furnace",{0,0.8000000119,0.01999999955},{0.4900000095,0.8000000119,0.5199999809}},
    {"assets/prefabs/deployable/io research table/io.table.deployed.prefab",3239470043u,Kind::Workbench,"Workbench",{0.0009645819664,1.118232489,-0.02115902305},{0.8198715448,1.118232489,0.4667704105}},
    {"assets/prefabs/deployable/large wood storage/box.wooden.large.prefab",2206646561u,Kind::LargeBox,"Large box",{0.001678168774,0.3948073983,5.960464478e-08},{0.8899999857,0.395255506,0.5230000019}},
    {"assets/prefabs/deployable/large wood storage/skins/abyss_dlc_large_wood_box/abyss_dlc_storage_horizontal/abyss_barrel_horizontal.prefab",339191443u,Kind::Barrel,"Storage barrel",{0.04443341494,0.4834358096,-0.01303219795},{0.7394217849,0.5165641904,0.5060825348}},
    {"assets/prefabs/deployable/large wood storage/skins/abyss_dlc_large_wood_box/abyss_dlc_storage_vertical/abyss_barrel_vertical.prefab",2794435815u,Kind::Barrel,"Storage barrel",{-0.01337423921,0.6623779535,0.002928525209},{0.4967482388,0.6655305624,0.4940165579}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_ammo/component.box.ammo.large.prefab",3854928623u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_armor/component.box.armor.large.prefab",528028244u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_charcoal/component.box.charcoal.large.prefab",2069829540u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_clothing/component.box.clothing.large.prefab",916817183u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_comps/component.box.comps.large.prefab",4199785085u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_explosives/component.box.explosives.large.prefab",3966119321u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_food/component.box.food.large.prefab",4013283025u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_guns/component.box.guns.large.prefab",3610735283u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_meds/component.box.meds.large.prefab",628186519u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_metal/component.box.metal.large.prefab",2121520844u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_ore/component.box.ore.large.prefab",1535470320u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_scrap/component.box.scrap.large.prefab",3603022102u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_stone/component.box.stone.large.prefab",807646626u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_sulfur/component.box.sulfur.large.prefab",2567266676u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_tools/component.box.tools.large.prefab",2302868354u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/component_storage_boxes_dlc/box_wood/component.box.wood.large.prefab",293427194u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8899999857,0.395255506,0.5299999714}},
    {"assets/prefabs/deployable/large wood storage/skins/industrial_dlc/industrial_storage_horizontal/industrial_storage_horizontal.prefab",849395666u,Kind::Barrel,"Storage barrel",{0.03503775597,0.4547272027,0.01642388105},{0.6885066032,0.4787032902,0.5039429069}},
    {"assets/prefabs/deployable/large wood storage/skins/industrial_dlc/industrial_storage_vertical/industrial_storage_vertical.prefab",1015225219u,Kind::Barrel,"Storage barrel",{-0.01337423921,0.6623779535,0.002928525209},{0.4967482388,0.6655305624,0.4940165579}},
    {"assets/prefabs/deployable/large wood storage/skins/jungle_dlc_large_wood_box/jungle_dlc_storage_horizontal/wicker_barrel.prefab",496929911u,Kind::Barrel,"Storage barrel",{0.03503775597,0.4547272027,0.01642388105},{0.6885066032,0.4787032902,0.5039429069}},
    {"assets/prefabs/deployable/large wood storage/skins/jungle_dlc_large_wood_box/jungle_dlc_storage_vertical/bamboo_barrel.prefab",1496407812u,Kind::Barrel,"Storage barrel",{-0.01118370891,0.6577011347,0.01118075848},{0.4990772903,0.6667710543,0.5214313269}},
    {"assets/prefabs/deployable/large wood storage/skins/medieval_large_wood_box/medieval.box.wooden.large.prefab",2142950612u,Kind::LargeBox,"Large box",{0,0.3948074281,5.960464478e-08},{0.8999999762,0.395255506,0.5256048441}},
    {"assets/prefabs/deployable/large wood storage/skins/warhammer_dlc_large_wood_box/krieg_storage_horizontal/krieg_storage_horizontal.prefab",295691137u,Kind::Barrel,"Storage barrel",{0.03503775597,0.4547272027,0.01642388105},{0.6885066032,0.4787032902,0.5039429069}},
    {"assets/prefabs/deployable/large wood storage/skins/warhammer_dlc_large_wood_box/krieg_storage_vertical/krieg_storage_vertical.prefab",2980428674u,Kind::Barrel,"Storage barrel",{-0.01337423921,0.6623779535,0.002928525209},{0.4967482388,0.6655305624,0.4940165579}},
    {"assets/prefabs/deployable/legacyfurnace/legacy_furnace.prefab",2013224025u,Kind::Furnace,"Furnace",{-0.001985490322,0.8000000119,0.003586769104},{0.5263881087,0.8000000119,0.5061473846}},
    {"assets/prefabs/deployable/playerioents/electricfurnace/electricfurnace.deployed.prefab",3808299817u,Kind::Furnace,"Furnace",{-0.002346992493,0.6000000238,-0.006760060787},{0.3723469973,0.6000000238,0.3767600656}},
    {"assets/prefabs/deployable/playerioents/electricfurnace/skins/industrial_electric_furnace/industrial_electric_furnace.deployed.prefab",3924463048u,Kind::Furnace,"Furnace",{-0.002346992493,0.6000000238,-0.006760060787},{0.3723469973,0.6000000238,0.3767600656}},
    {"assets/prefabs/deployable/tier 1 workbench/workbench1.deployed.prefab",2561955800u,Kind::Workbench,"Workbench",{0.0009645819664,1.118232489,-0.02115902305},{0.8198715448,1.118232489,0.4667704105}},
    {"assets/prefabs/deployable/tier 2 workbench/workbench2.deployed.prefab",601265145u,Kind::Workbench,"Workbench",{0.0009645819664,1.118232489,-0.02115902305},{0.8198715448,1.118232489,0.4667704105}},
    {"assets/prefabs/deployable/tier 3 workbench/workbench3.deployed.prefab",2764275075u,Kind::Workbench,"Workbench",{-0.03999999911,1.018767357,0.03543174267},{1.120000005,1.019214153,0.5101551414}},
    {"assets/prefabs/deployable/tool cupboard/cupboard.tool.deployed.prefab",2476970476u,Kind::ToolCupboard,"Tool cupboard",{0.0008216500282,0.9542574883,0.01125743985},{0.5716606379,0.955750227,0.4443157613}},
    {"assets/prefabs/deployable/tool cupboard/retro/cupboard.tool.retro.deployed.prefab",785685130u,Kind::ToolCupboard,"Tool cupboard",{0.0008216500282,0.9542574883,0.01125743985},{0.5716606379,0.955750227,0.4443157613}},
    {"assets/prefabs/deployable/tool cupboard/shockbyte/cupboard.tool.shockbyte.deployed.prefab",3932172323u,Kind::ToolCupboard,"Tool cupboard",{0.0008216500282,0.9542574883,0.01125743985},{0.5716606379,0.955750227,0.4443157613}},
    {"assets/prefabs/deployable/woodenbox/skins/pilot_hazmat_wooden_box/pilot_hazmat_woodbox_deployed.prefab",2203540697u,Kind::SmallBox,"Small box",{8.526444435e-05,0.2776476145,1.192092896e-07},{0.484238714,0.2776476145,0.3719889522}},
    {"assets/prefabs/deployable/woodenbox/woodbox_deployed.prefab",1560881570u,Kind::SmallBox,"Small box",{8.526444435e-05,0.2776476145,1.192092896e-07},{0.484238714,0.2776476145,0.3719889522}},
    {"assets/prefabs/misc/decor_dlc/storagebarrel/storage_barrel_b.prefab",1502013593u,Kind::Barrel,"Storage barrel",{-0.01145285368,0.6727850437,-0.001147687435},{0.4981656075,0.6555486917,0.5049256682}},
    {"assets/prefabs/misc/decor_dlc/storagebarrel/storage_barrel_c.prefab",2261122309u,Kind::Barrel,"Storage barrel",{0.01458862424,0.4699999988,1.192092896e-07},{0.6779913902,0.4699999988,0.5169671774}},
}};
inline const Definition* find(const std::string& path){for(const auto& d:definitions)if(path==d.path)return &d;return nullptr;}
inline const Definition* find(std::uint32_t id){for(const auto& d:definitions)if(id==d.prefabId)return &d;return nullptr;}
}
