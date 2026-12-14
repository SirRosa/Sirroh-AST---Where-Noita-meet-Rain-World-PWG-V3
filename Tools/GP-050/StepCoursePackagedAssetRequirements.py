"""Cook requirements from actual CP187 runtime fault and literal native asset scan."""
CP188_DIRS = (
    "/AST_PWGv3/GP030A3",
    "/AST_StateManager/Blueprints/Pawn",
    "/AST_StateManager/Maps/LevelPrototyping/Meshes",
    "/Game/Levels/LevelPrototyping/Obstacles",
    "/Game/ZL_retroCaves/Meshes/decos",
    "/AST_InventorySystem/Effects/Meshes/Rocks",
    "/AST_InventorySystem/Effects/Textures/Rocks",
    "/Game/Systems/Sprite2Bone/Materials",
    "/Game/Systems/Sprite2Bone/Biomes",
    "/Game/POIPrototype",
    "/Game/Sirroh/Integration",
    "/Game/Characters/GrimModular/Materials",
)
CP188_ASSETS = (
    "/AST_InventorySystem/Effects/Meshes/Rocks/Debris_Chunk1",
    "/AST_InventorySystem/Effects/Meshes/Rocks/Debris_Chunk2",
    "/AST_InventorySystem/Effects/Meshes/Rocks/Debris_Chunk3",
    "/AST_InventorySystem/Effects/Meshes/Rocks/ultkedqjw_LOD7",
    "/AST_InventorySystem/Effects/Textures/Rocks/Debris_Chunk1_BaseColor",
    "/AST_InventorySystem/Effects/Textures/Rocks/Debris_Chunk2_BaseColor",
    "/AST_InventorySystem/Effects/Textures/Rocks/Debris_Chunk3_BaseColor",
    "/AST_InventorySystem/Effects/Textures/Rocks/ultkedqjw_4K_Albedo",
    "/AST_PWGv3/GP030A3/M_TerrainA3",
    "/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverNPC",
    "/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverNPC_Ragdoll",
    "/AST_StateManager/Maps/LevelPrototyping/Meshes/SM_Cube",
    "/Game/Characters/GrimModular/Materials/M_Grim_PreviewUI",
    "/Game/Levels/LevelPrototyping/Obstacles/BP_PhysicsObstacle_MovingPlatform",
    "/Game/POIPrototype/DT_POIExamples",
    "/Game/POIPrototype/M_POIImage",
    "/Game/Sirroh/Integration/BP_SirrohASTNPC",
    "/Game/Systems/Sprite2Bone/Biomes/BP_PWGEnvironmentV2",
    "/Game/Systems/Sprite2Bone/Biomes/Meadow/Meadow_Bushes/Meadows_Bush_Atlas",
    "/Game/Systems/Sprite2Bone/Biomes/Meadow/Meadow_Clouds/Meadows_Clouds_Atlas_01",
    "/Game/Systems/Sprite2Bone/Materials/M_PWG_Overhang",
    "/Game/ZL_retroCaves/Meshes/decos/m_deco_cave_mushromBlueA",
    "/Game/ZL_retroCaves/Meshes/decos/m_deco_cave_rockA",
)
def relative(asset):
    mount, rest = asset.lstrip("/").split("/", 1)
    return ("Content/" if mount == "Game" else "Plugins/"+mount+"/Content/")+rest+".uasset"
def requirements():
    return tuple(relative(x) for x in CP188_ASSETS)
