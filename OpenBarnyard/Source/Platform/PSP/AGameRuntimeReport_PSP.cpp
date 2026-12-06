#include "pch.h"

#include "AGameRuntimeReport_PSP.h"

#include <Core/TMemory.h>
#include <Math/TMath.h>
#include <Platform/PSP/TRenderMemory_PSP.h>
#include <Platform/PSP/TAnimationMemory_PSP.h>
#include <Platform/PSP/Input/TInputInterface_PSP.h>
#include <Toshi/TStringManager.h>

#include <pspiofilemgr.h>

#include <cstdio>

TOSHI_NAMESPACE_USING

static AGameRuntimeReport_PSP s_GameRuntimeReport_PSP = {};

AGameRuntimeReport_PSP& AGetGameRuntimeReport_PSP()
{
	return s_GameRuntimeReport_PSP;
}

static void ACopyGameRuntimeString_PSP( TCHAR* a_szDestination, TSIZE a_uiCapacity, const TCHAR* a_szSource )
{
	if ( a_uiCapacity == 0 )
		return;

	TStringManager::String8Copy(
		a_szDestination,
		a_szSource != TNULL ? a_szSource : "",
		a_uiCapacity
	);
	a_szDestination[ a_uiCapacity - 1 ] = '\0';
}

void ASetGameRuntimePhase_PSP( const TCHAR* a_szPhase )
{
	ACopyGameRuntimeString_PSP(
		s_GameRuntimeReport_PSP.szPhase,
		TARRAYSIZE( s_GameRuntimeReport_PSP.szPhase ),
		a_szPhase
	);
	AWriteGameRuntimeReport_PSP();
}

void ASetGameRuntimePicture_PSP( const TCHAR* a_szPicture )
{
	ACopyGameRuntimeString_PSP(
		s_GameRuntimeReport_PSP.szPicture,
		TARRAYSIZE( s_GameRuntimeReport_PSP.szPicture ),
		a_szPicture
	);
}

void ASetGameRuntimeFailedPath_PSP( const TCHAR* a_szPath )
{
	ACopyGameRuntimeString_PSP(
		s_GameRuntimeReport_PSP.szFailedPath,
		TARRAYSIZE( s_GameRuntimeReport_PSP.szFailedPath ),
		a_szPath
	);
}

void AUpdateGameRuntimeMemory_PSP()
{
	if ( g_pMemory != TNULL )
	{
		TMemory::MemInfo oMemoryInfo;
		TMemory::GetMemInfo( oMemoryInfo, g_pMemory->GetGlobalBlock() );
		s_GameRuntimeReport_PSP.uiHeapFree        = oMemoryInfo.m_uiTotalFree;
		s_GameRuntimeReport_PSP.uiHeapLargestHole = oMemoryInfo.m_uiLargestHole;
		s_GameRuntimeReport_PSP.uiHeapUsed        = oMemoryInfo.m_uiTotalUsed;
	}

	const TRenderMemoryStats_PSP oRenderMemory = TRenderMemory_PSP::GetStats();
	s_GameRuntimeReport_PSP.uiRenderMainCurrent = oRenderMemory.uiMainCurrent;
	s_GameRuntimeReport_PSP.uiRenderMainPeak    = oRenderMemory.uiMainPeak;
	s_GameRuntimeReport_PSP.uiRenderMainBudget  = oRenderMemory.uiMainBudget;
}

void AWriteGameRuntimeReport_PSP()
{
	if ( TInputInterface::IsSingletonCreated() )
	{
		TInputInterface_PSP* pInputInterface = TSTATICCAST( TInputInterface_PSP, TInputInterface::GetSingleton() );
		const TInputDeviceController_PSP& rController = pInputInterface->GetController();
		s_GameRuntimeReport_PSP.uiControllerButtons = rController.GetCurrentButtons_PSP();
		s_GameRuntimeReport_PSP.uiControllerObservedButtons = rController.GetObservedButtons_PSP();
		s_GameRuntimeReport_PSP.uiControllerNonZeroButtonSamples = rController.GetNonZeroButtonSamples_PSP();
	}

	static TCHAR s_aReportBuffer_PSP[ 5760 ];
	TCHAR szActorDraws[ AGameRuntimeReport_PSP::MAX_OPENING_SHOTS * 11 + 1 ];
	TCHAR szContinuationDraws[ sizeof( szActorDraws ) ];
	TSIZE uiActorOffset = 0;
	TSIZE uiContinuationOffset = 0;
	for ( TUINT i = 0; i < AGameRuntimeReport_PSP::MAX_OPENING_SHOTS; i++ )
	{
		const TCHAR* szFormat = i == 0 ? "%u" : ",%u";
		uiActorOffset += std::snprintf( szActorDraws + uiActorOffset, sizeof( szActorDraws ) - uiActorOffset,
		                                szFormat, s_GameRuntimeReport_PSP.auiNewGameActorDraws[ i ] );
		uiContinuationOffset += std::snprintf( szContinuationDraws + uiContinuationOffset, sizeof( szContinuationDraws ) - uiContinuationOffset,
		                                       szFormat, s_GameRuntimeReport_PSP.auiNewGameContinuationActorDraws[ i ] );
	}
	const TAnimationMemoryStats_PSP oAnimation = TAnimationMemory_PSP::GetStats();
	const TINT iLength = std::snprintf(
		s_aReportBuffer_PSP,
		TARRAYSIZE( s_aReportBuffer_PSP ),
		"version=41\n"
		"phase=%s\n"
		"engine=%d\n"
		"application=%d\n"
		"root=%d\n"
		"gui2=%d\n"
		"gui_system=%d\n"
		"controls=%d\n"
		"picture=%s\n"
		"picture_tiles=%d\n"
		"failed_path=%s\n"
		"heap_free=%u\n"
		"heap_largest_hole=%u\n"
		"heap_used=%u\n"
		"render_main_current=%u\n"
		"render_main_peak=%u\n"
		"render_main_budget=%u\n"
		"renderer_frames=%u\n"
		"frontend_terrain_loaded=%d\n"
		"frontend_terrain_meshes=%u\n"
		"frontend_terrain_draws=%u\n"
		"frontend_terrain_scale=%.6f\n"
		"frontend_terrain_pack_loaded=%d\n"
		"frontend_terrain_pack_models=%u\n"
		"frontend_terrain_pack_textures=%u\n"
		"frontend_terrain_pack_draws=%u\n"
		"frontend_grass_loaded=%d\n"
		"frontend_grass_models=%u\n"
		"frontend_grass_textures=%u\n"
		"frontend_grass_draws=%u\n"
		"frontend_glow_loaded=%d\n"
		"frontend_glow_models=%u\n"
		"frontend_glow_textures=%u\n"
		"frontend_glow_draws=%u\n"
		"frontend_barnnorth_loaded=%d\n"
		"frontend_barnnorth_models=%u\n"
		"frontend_barnnorth_textures=%u\n"
		"frontend_barnnorth_draws=%u\n"
		"frontend_bgbarneast_loaded=%d\n"
		"frontend_bgbarneast_models=%u\n"
		"frontend_bgbarneast_textures=%u\n"
		"frontend_bgbarneast_draws=%u\n"
		"frontend_bgbarnwest_loaded=%d\n"
		"frontend_bgbarnwest_models=%u\n"
		"frontend_bgbarnwest_textures=%u\n"
		"frontend_bgbarnwest_draws=%u\n"
		"frontend_hillbase_loaded=%d\n"
		"frontend_hillbase_models=%u\n"
		"frontend_hillbase_textures=%u\n"
		"frontend_hillbase_draws=%u\n"
		"frontend_hilltop_loaded=%d\n"
		"frontend_hilltop_models=%u\n"
		"frontend_hilltop_textures=%u\n"
		"frontend_hilltop_draws=%u\n"
		"frontend_meadowsouth_loaded=%d\n"
		"frontend_meadowsouth_models=%u\n"
		"frontend_meadowsouth_textures=%u\n"
		"frontend_meadowsouth_draws=%u\n"
		"frontend_instances_loaded=%d\n"
		"frontend_instance_packs=%u\n"
		"frontend_instances=%u\n"
		"frontend_instance_models=%u\n"
		"frontend_instance_textures=%u\n"
		"frontend_instance_draws=%u\n"
		"frontend_hour=%.6f\n"
		"frontend_barnsign_loaded=%d\n"
		"frontend_barnsign_meshes=%u\n"
		"frontend_barnsign_draws=%u\n"
		"frontend_camera_loaded=%d\n"
		"frontend_camera_frames=%u\n"
		"frontend_camera_sample_rate=%u\n"
		"frontend_camera_position=%.6f,%.6f,%.6f\n"
		"frontend_camera_direction=%.6f,%.6f,%.6f\n"
		"frontend_camera_up=%.6f,%.6f,%.6f\n"
		"picture_render_frames=%u\n"
		"picture_draws=%u\n"
		"gui_colour_draws=%u\n"
		"gui_quad_draws=%u\n"
		"gui_rotated_quad_draws=%u\n"
		"last_gui_colour=%08x\n"
		"controller_buttons=%08x\n"
		"controller_observed_buttons=%08x\n"
		"controller_nonzero_button_samples=%u\n"
		"menu_state=%d\n"
		"menu_focus=%d\n"
		"menu_last_pressed_doodad=%d\n"
		"menu_input_down_count=%u\n"
		"menu_last_command=%d\n"
		"menu_last_event_type=%d\n"
		"menu_last_doodad=%d\n"
		"menu_last_action_command=%d\n"
		"menu_last_action_event_type=%d\n"
		"menu_last_action_doodad=%d\n"
		"menu_action_command_count=%u\n"
		"menu_command_up_count=%u\n"
		"menu_command_down_count=%u\n"
		"menu_command_ok_count=%u\n"
		"menu_activated_button=%d\n"
		"menu_activation_count=%u\n"
		"menu_close_count=%u\n"
		"new_game_requested_slot=%d\n"
		"new_game_script_tracks=%d\n"
		"new_game_terrain_meshes=%u\n"
		"new_game_terrain_textures=%u\n"
		"new_game_terrain_bytes=%u\n"
		"new_game_terrain_heap_free=%u\n"
		"new_game_terrain_released=%d\n"
		"new_game_opening_draws=%u\n"
		"new_game_opening_frames=%u\n"
		"new_game_sky_draws=%u\n"
		"new_game_opening_shot=%u\n"
		"new_game_actor_draws_shot1=%u\n"
		"new_game_actor_draws_shot2=%u\n"
		"new_game_actor_draws_shot3=%u\n"
		"new_game_actor_draws_by_shot=%s\n"
		"new_game_continuation_shot=%u\n"
		"new_game_continuation_actor_draws_by_shot=%s\n"
		"new_game_continuation_voice_ms=%d\n"
		"new_game_beady_int_day=%d\n"
		"new_game_sim_start_ready=%d\n"
		"new_game_sim_collision_packs=%u\n"
		"new_game_sim_collision_triangles=%u\n"
		"new_game_sim_area=%d\n"
		"new_game_sim_spawn=%.6f,%.6f,%.6f\n"
		"new_game_sim_facing=%.6f,%.6f,%.6f\n"
		"new_game_sim_ground_y=%.6f\n"
		"sim_frames=%u\n"
		"sim_updates=%u\n"
		"sim_terrain_meshes=%u\n"
		"sim_terrain_textures=%u\n"
		"sim_terrain_draws=%u\n"
		"sim_farm_objects=%u\n"
		"sim_farm_draws=%u\n"
		"sim_farm_collision_triangles=%u\n"
		"sim_miles_welcome_line=%u\n"
		"sim_story_tier=%u\n"
		"sim_loading_pictures=%02x\n"
		"sim_quest_animals=%u\n"
		"sim_quest_animal_draws=%u\n"
		"sim_quest_offer=%d\n"
		"sim_quest_offer_line=%u\n"
		"sim_quest_assigned_mask=%02x\n"
		"sim_quest_completed_mask=%02x\n"
		"sim_recipe_rock_draws=%u\n"
		"sim_recipe_page=%d\n"
		"sim_apple_pie_recipe=%d\n"
		"sim_pig_quest_element=%u\n"
		"sim_apples=%u\n"
		"sim_flour=%u\n"
		"sim_apple_pies=%u\n"
		"sim_sack_coins=%u\n"
		"sim_kitchen=%d\n"
		"sim_sunglasses=%d\n"
		"sim_squirt_enabled=%d\n"
		"sim_milk_shots=%u\n"
		"sim_milk_draws=%u\n"
		"sim_squirted_animals=%u\n"
		"sim_squirt_required=%u\n"
		"sim_farm_animal_draws=%u\n"
		"sim_sky_draws=%u\n"
		"sim_trees_resident=%u\n"
		"sim_trees_drawn=%u\n"
		"sim_tree_draws=%u\n"
		"sim_tree_fades=%u\n"
		"sim_tree_fades_peak=%u\n"
		"sim_player_draws=%u\n"
		"sim_miles_loaded=%d\n"
		"sim_player_lighting=%d\n"
		"sim_miles_lighting=%d\n"
		"sim_player_light_maps=%u\n"
		"sim_miles_light_maps=%u\n"
		"sim_miles_draws=%u\n"
		"sim_miles_pose_updates=%u\n"
		"sim_shadow_draws=%u\n"
		"sim_marker_draws=%u\n"
		"sim_fog_active=%d\n"
		"sim_miles_position=%.6f,%.6f,%.6f\n"
		"sim_player_steering=%d\n"
		"sim_player_position=%.6f,%.6f,%.6f\n"
		"sim_player_speed=%.4f\n"
		"sim_player_motion=%u\n"
		"sim_player_motion_mask=%u\n"
		"sim_terrain_contacts=%u\n"
		"sim_terrain_slides=%u\n"
		"sim_tree_capsules=%u\n"
		"sim_tree_contacts=%u\n"
		"sim_tree_last_locator=%d\n"
		"sim_terrain_collision_mask=%02x\n"
		"sim_collision_resident_packs=%u\n"
		"sim_collision_resident_bytes=%u\n"
		"sim_collision_peak_bytes=%u\n"
		"sim_terrain_swaps=%u\n"
		"sim_terrain_swap_failures=%u\n"
		"sim_terrain_row=%s\n"
		"sim_camera_position=%.6f,%.6f,%.6f\n"
		"sim_camera_distance=%.4f\n"
		"sim_camera_min_distance=%.4f\n"
		"new_game_player_page=%d\n"
		"new_game_player_gender=%d\n"
		"new_game_player_costume=%d\n"
		"new_game_player_name_length=%u\n"
		"new_game_player_accepted=%d\n"
		"new_game_player_voice=%d\n"
		"animation_live_vertices=%u\n"
		"animation_peak_vertices=%u\n"
		"animation_sample_bytes=%u\n"
		"new_game_voice_ms=%d\n"
		"new_game_voice_underruns=%u\n"
		"new_game_voice_non_silent_blocks=%u\n"
		"option_effects=%d\n"
		"option_music=%d\n"
		"option_speech=%d\n"
		"option_inverted=%d\n"
		"option_sensitivity=%.6f\n"
		"menu_audio_ready=%d\n"
		"menu_audio_last_cue=%d\n"
		"menu_audio_cues=%u\n"
		"menu_audio_vo_cues=%u\n"
		"menu_audio_non_silent_blocks=%u\n"
		"menu_music_ready=%d\n"
		"menu_music_position_ms=%d\n"
		"menu_music_loops=%u\n"
		"menu_music_underruns=%u\n"
		"menu_music_gain_per_mille=%u\n",
		s_GameRuntimeReport_PSP.szPhase,
		s_GameRuntimeReport_PSP.bEngineCreated,
		s_GameRuntimeReport_PSP.bApplicationCreated,
		s_GameRuntimeReport_PSP.bRootCreated,
		s_GameRuntimeReport_PSP.bGUI2Created,
		s_GameRuntimeReport_PSP.bGUISystemCreated,
		s_GameRuntimeReport_PSP.bControlsLoaded,
		s_GameRuntimeReport_PSP.szPicture,
		s_GameRuntimeReport_PSP.iPictureTiles,
		s_GameRuntimeReport_PSP.szFailedPath,
		TUINT( s_GameRuntimeReport_PSP.uiHeapFree ),
		TUINT( s_GameRuntimeReport_PSP.uiHeapLargestHole ),
		TUINT( s_GameRuntimeReport_PSP.uiHeapUsed ),
		TUINT( s_GameRuntimeReport_PSP.uiRenderMainCurrent ),
		TUINT( s_GameRuntimeReport_PSP.uiRenderMainPeak ),
		TUINT( s_GameRuntimeReport_PSP.uiRenderMainBudget ),
		s_GameRuntimeReport_PSP.uiRendererFrames,
		s_GameRuntimeReport_PSP.bFrontendTerrainLoaded,
		s_GameRuntimeReport_PSP.uiFrontendTerrainMeshes,
		s_GameRuntimeReport_PSP.uiFrontendTerrainDraws,
		s_GameRuntimeReport_PSP.fFrontendTerrainScale,
		s_GameRuntimeReport_PSP.bFrontendTerrainPackLoaded,
		s_GameRuntimeReport_PSP.uiFrontendTerrainPackModels,
		s_GameRuntimeReport_PSP.uiFrontendTerrainPackTextures,
		s_GameRuntimeReport_PSP.uiFrontendTerrainPackDraws,
		s_GameRuntimeReport_PSP.bFrontendGrassLoaded,
		s_GameRuntimeReport_PSP.uiFrontendGrassModels,
		s_GameRuntimeReport_PSP.uiFrontendGrassTextures,
		s_GameRuntimeReport_PSP.uiFrontendGrassDraws,
		s_GameRuntimeReport_PSP.bFrontendGlowLoaded,
		s_GameRuntimeReport_PSP.uiFrontendGlowModels,
		s_GameRuntimeReport_PSP.uiFrontendGlowTextures,
		s_GameRuntimeReport_PSP.uiFrontendGlowDraws,
		s_GameRuntimeReport_PSP.bFrontendBarnnorthLoaded,
		s_GameRuntimeReport_PSP.uiFrontendBarnnorthModels,
		s_GameRuntimeReport_PSP.uiFrontendBarnnorthTextures,
		s_GameRuntimeReport_PSP.uiFrontendBarnnorthDraws,
		s_GameRuntimeReport_PSP.bFrontendBGbarneastLoaded,
		s_GameRuntimeReport_PSP.uiFrontendBGbarneastModels,
		s_GameRuntimeReport_PSP.uiFrontendBGbarneastTextures,
		s_GameRuntimeReport_PSP.uiFrontendBGbarneastDraws,
		s_GameRuntimeReport_PSP.bFrontendBGbarnwestLoaded,
		s_GameRuntimeReport_PSP.uiFrontendBGbarnwestModels,
		s_GameRuntimeReport_PSP.uiFrontendBGbarnwestTextures,
		s_GameRuntimeReport_PSP.uiFrontendBGbarnwestDraws,
		s_GameRuntimeReport_PSP.bFrontendHillbaseLoaded,
		s_GameRuntimeReport_PSP.uiFrontendHillbaseModels,
		s_GameRuntimeReport_PSP.uiFrontendHillbaseTextures,
		s_GameRuntimeReport_PSP.uiFrontendHillbaseDraws,
		s_GameRuntimeReport_PSP.bFrontendHilltopLoaded,
		s_GameRuntimeReport_PSP.uiFrontendHilltopModels,
		s_GameRuntimeReport_PSP.uiFrontendHilltopTextures,
		s_GameRuntimeReport_PSP.uiFrontendHilltopDraws,
		s_GameRuntimeReport_PSP.bFrontendMeadowsouthLoaded,
		s_GameRuntimeReport_PSP.uiFrontendMeadowsouthModels,
		s_GameRuntimeReport_PSP.uiFrontendMeadowsouthTextures,
		s_GameRuntimeReport_PSP.uiFrontendMeadowsouthDraws,
		s_GameRuntimeReport_PSP.bFrontendInstancesLoaded,
		s_GameRuntimeReport_PSP.uiFrontendInstancePacks,
		s_GameRuntimeReport_PSP.uiFrontendInstances,
		s_GameRuntimeReport_PSP.uiFrontendInstanceModels,
		s_GameRuntimeReport_PSP.uiFrontendInstanceTextures,
		s_GameRuntimeReport_PSP.uiFrontendInstanceDraws,
		s_GameRuntimeReport_PSP.fFrontendHour,
		s_GameRuntimeReport_PSP.bFrontendBarnSignLoaded,
		s_GameRuntimeReport_PSP.uiFrontendBarnSignMeshes,
		s_GameRuntimeReport_PSP.uiFrontendBarnSignDraws,
		s_GameRuntimeReport_PSP.bFrontendCameraLoaded,
		s_GameRuntimeReport_PSP.uiFrontendCameraFrames,
		s_GameRuntimeReport_PSP.uiFrontendCameraSampleRate,
		s_GameRuntimeReport_PSP.fFrontendCameraX,
		s_GameRuntimeReport_PSP.fFrontendCameraY,
		s_GameRuntimeReport_PSP.fFrontendCameraZ,
		s_GameRuntimeReport_PSP.fFrontendCameraDirectionX,
		s_GameRuntimeReport_PSP.fFrontendCameraDirectionY,
		s_GameRuntimeReport_PSP.fFrontendCameraDirectionZ,
		s_GameRuntimeReport_PSP.fFrontendCameraUpX,
		s_GameRuntimeReport_PSP.fFrontendCameraUpY,
		s_GameRuntimeReport_PSP.fFrontendCameraUpZ,
		s_GameRuntimeReport_PSP.uiPictureRenderFrames,
		s_GameRuntimeReport_PSP.uiPictureDraws,
		s_GameRuntimeReport_PSP.uiGUIColourDraws,
		s_GameRuntimeReport_PSP.uiGUIQuadDraws,
		s_GameRuntimeReport_PSP.uiGUIRotatedQuadDraws,
		s_GameRuntimeReport_PSP.uiLastGUIColour,
		s_GameRuntimeReport_PSP.uiControllerButtons,
		s_GameRuntimeReport_PSP.uiControllerObservedButtons,
		s_GameRuntimeReport_PSP.uiControllerNonZeroButtonSamples,
		s_GameRuntimeReport_PSP.iMenuState,
		s_GameRuntimeReport_PSP.iMenuFocusID,
		s_GameRuntimeReport_PSP.iMenuLastPressedDoodad,
		s_GameRuntimeReport_PSP.uiMenuInputDownCount,
		s_GameRuntimeReport_PSP.iMenuLastCommand,
		s_GameRuntimeReport_PSP.iMenuLastEventType,
		s_GameRuntimeReport_PSP.iMenuLastDoodad,
		s_GameRuntimeReport_PSP.iMenuLastActionCommand,
		s_GameRuntimeReport_PSP.iMenuLastActionEventType,
		s_GameRuntimeReport_PSP.iMenuLastActionDoodad,
		s_GameRuntimeReport_PSP.uiMenuActionCommandCount,
		s_GameRuntimeReport_PSP.uiMenuCommandUpCount,
		s_GameRuntimeReport_PSP.uiMenuCommandDownCount,
		s_GameRuntimeReport_PSP.uiMenuCommandOKCount,
		s_GameRuntimeReport_PSP.iMenuActivatedButtonID,
		s_GameRuntimeReport_PSP.uiMenuActivationCount,
		s_GameRuntimeReport_PSP.uiMenuCloseCount,
		s_GameRuntimeReport_PSP.iNewGameRequestedSlot,
		s_GameRuntimeReport_PSP.iNewGameScriptTracks,
		s_GameRuntimeReport_PSP.uiNewGameTerrainMeshes,
		s_GameRuntimeReport_PSP.uiNewGameTerrainTextures,
		s_GameRuntimeReport_PSP.uiNewGameTerrainBytes,
		s_GameRuntimeReport_PSP.uiNewGameTerrainHeapFree,
		s_GameRuntimeReport_PSP.bNewGameTerrainReleased,
		s_GameRuntimeReport_PSP.uiNewGameOpeningDraws,
		s_GameRuntimeReport_PSP.uiNewGameOpeningFrames,
		s_GameRuntimeReport_PSP.uiNewGameSkyDraws,
		s_GameRuntimeReport_PSP.uiNewGameOpeningShot,
		s_GameRuntimeReport_PSP.auiNewGameActorDraws[ 0 ],
		s_GameRuntimeReport_PSP.auiNewGameActorDraws[ 1 ],
		s_GameRuntimeReport_PSP.auiNewGameActorDraws[ 2 ],
		szActorDraws,
		s_GameRuntimeReport_PSP.uiNewGameContinuationShot,
		szContinuationDraws,
		s_GameRuntimeReport_PSP.iNewGameContinuationVoiceMS,
		s_GameRuntimeReport_PSP.bNewGameBeadyIntDay,
		s_GameRuntimeReport_PSP.bNewGameSimStartReady,
		s_GameRuntimeReport_PSP.uiNewGameSimCollisionPacks,
		s_GameRuntimeReport_PSP.uiNewGameSimCollisionTriangles,
		s_GameRuntimeReport_PSP.oNewGameSimStart.iArea,
		s_GameRuntimeReport_PSP.oNewGameSimStart.vPosition.x,
		s_GameRuntimeReport_PSP.oNewGameSimStart.vPosition.y,
		s_GameRuntimeReport_PSP.oNewGameSimStart.vPosition.z,
		s_GameRuntimeReport_PSP.oNewGameSimStart.vFacing.x,
		s_GameRuntimeReport_PSP.oNewGameSimStart.vFacing.y,
		s_GameRuntimeReport_PSP.oNewGameSimStart.vFacing.z,
		s_GameRuntimeReport_PSP.oNewGameSimStart.fGroundY,
		s_GameRuntimeReport_PSP.uiSimFrames,
		s_GameRuntimeReport_PSP.uiSimUpdates,
		s_GameRuntimeReport_PSP.uiSimTerrainMeshes,
		s_GameRuntimeReport_PSP.uiSimTerrainTextures,
		s_GameRuntimeReport_PSP.uiSimTerrainDraws,
		s_GameRuntimeReport_PSP.uiSimFarmObjects,
		s_GameRuntimeReport_PSP.uiSimFarmDraws,
		s_GameRuntimeReport_PSP.uiSimFarmCollisionTriangles,
		s_GameRuntimeReport_PSP.uiSimMilesWelcomeLine,
		s_GameRuntimeReport_PSP.uiSimStoryTier,
		s_GameRuntimeReport_PSP.uiSimLoadingPictures,
		s_GameRuntimeReport_PSP.uiSimQuestAnimals,
		s_GameRuntimeReport_PSP.uiSimQuestAnimalDraws,
		s_GameRuntimeReport_PSP.iSimQuestOffer,
		s_GameRuntimeReport_PSP.uiSimQuestOfferLine,
		s_GameRuntimeReport_PSP.uiSimQuestAssignedMask,
		s_GameRuntimeReport_PSP.uiSimQuestCompletedMask,
		s_GameRuntimeReport_PSP.uiSimRecipeRockDraws,
		s_GameRuntimeReport_PSP.bSimRecipePage,
		s_GameRuntimeReport_PSP.bSimApplePieRecipe,
		s_GameRuntimeReport_PSP.uiSimPigQuestElement,
		s_GameRuntimeReport_PSP.uiSimApples,
		s_GameRuntimeReport_PSP.uiSimFlour,
		s_GameRuntimeReport_PSP.uiSimApplePies,
		s_GameRuntimeReport_PSP.uiSimSackCoins,
		TINT( s_GameRuntimeReport_PSP.bSimKitchen ),
		TINT( s_GameRuntimeReport_PSP.bSimSunglasses ),
		TINT( s_GameRuntimeReport_PSP.bSimSquirtEnabled ),
		s_GameRuntimeReport_PSP.uiSimMilkShots,
		s_GameRuntimeReport_PSP.uiSimMilkDraws,
		s_GameRuntimeReport_PSP.uiSimSquirtedAnimals,
		s_GameRuntimeReport_PSP.uiSimSquirtRequired,
		s_GameRuntimeReport_PSP.uiSimFarmAnimalDraws,
		s_GameRuntimeReport_PSP.uiSimSkyDraws,
		s_GameRuntimeReport_PSP.uiSimTreesResident,
		s_GameRuntimeReport_PSP.uiSimTreesDrawn,
		s_GameRuntimeReport_PSP.uiSimTreeDraws,
		s_GameRuntimeReport_PSP.uiSimTreeFades,
		s_GameRuntimeReport_PSP.uiSimTreeFadesPeak,
		s_GameRuntimeReport_PSP.uiSimPlayerDraws,
		s_GameRuntimeReport_PSP.bSimMilesLoaded,
		s_GameRuntimeReport_PSP.bSimPlayerLighting,
		s_GameRuntimeReport_PSP.bSimMilesLighting,
		s_GameRuntimeReport_PSP.uiSimPlayerLightMaps,
		s_GameRuntimeReport_PSP.uiSimMilesLightMaps,
		s_GameRuntimeReport_PSP.uiSimMilesDraws,
		s_GameRuntimeReport_PSP.uiSimMilesPoseUpdates,
		s_GameRuntimeReport_PSP.uiSimShadowDraws,
		s_GameRuntimeReport_PSP.uiSimMarkerDraws,
		s_GameRuntimeReport_PSP.bSimFogActive,
		s_GameRuntimeReport_PSP.vSimMilesPosition.x,
		s_GameRuntimeReport_PSP.vSimMilesPosition.y,
		s_GameRuntimeReport_PSP.vSimMilesPosition.z,
		s_GameRuntimeReport_PSP.bSimPlayerSteering,
		s_GameRuntimeReport_PSP.vSimPlayerPosition.x,
		s_GameRuntimeReport_PSP.vSimPlayerPosition.y,
		s_GameRuntimeReport_PSP.vSimPlayerPosition.z,
		s_GameRuntimeReport_PSP.fSimPlayerSpeed,
		s_GameRuntimeReport_PSP.uiSimPlayerMotion,
		s_GameRuntimeReport_PSP.uiSimPlayerMotionMask,
		s_GameRuntimeReport_PSP.uiSimTerrainContacts,
		s_GameRuntimeReport_PSP.uiSimTerrainSlides,
		s_GameRuntimeReport_PSP.uiSimTreeCapsules,
		s_GameRuntimeReport_PSP.uiSimTreeContacts,
		s_GameRuntimeReport_PSP.iSimTreeLastLocator,
		s_GameRuntimeReport_PSP.uiSimTerrainCollisionMask,
		s_GameRuntimeReport_PSP.uiSimCollisionResidentPacks,
		s_GameRuntimeReport_PSP.uiSimCollisionResidentBytes,
		s_GameRuntimeReport_PSP.uiSimCollisionPeakBytes,
		s_GameRuntimeReport_PSP.uiSimTerrainSwaps,
		s_GameRuntimeReport_PSP.uiSimTerrainSwapFailures,
		s_GameRuntimeReport_PSP.szSimTerrainRow,
		s_GameRuntimeReport_PSP.vSimCameraPosition.x,
		s_GameRuntimeReport_PSP.vSimCameraPosition.y,
		s_GameRuntimeReport_PSP.vSimCameraPosition.z,
		s_GameRuntimeReport_PSP.fSimCameraDistance,
		s_GameRuntimeReport_PSP.fSimCameraMinDistance,
		s_GameRuntimeReport_PSP.iNewGamePlayerPage,
		s_GameRuntimeReport_PSP.iNewGamePlayerGender,
		s_GameRuntimeReport_PSP.iNewGamePlayerCostume,
		s_GameRuntimeReport_PSP.uiNewGamePlayerNameLength,
		s_GameRuntimeReport_PSP.bNewGamePlayerAccepted,
		s_GameRuntimeReport_PSP.iNewGamePlayerVoice,
		oAnimation.uiAnimatedVertices,
		oAnimation.uiAnimatedVertexPeak,
		TUINT( oAnimation.uiSampleCurrent ),
		s_GameRuntimeReport_PSP.iNewGameVoiceMS,
		s_GameRuntimeReport_PSP.uiNewGameVoiceUnderruns,
		s_GameRuntimeReport_PSP.uiNewGameVoiceNonSilentBlocks,
		s_GameRuntimeReport_PSP.iOptionEffects,
		s_GameRuntimeReport_PSP.iOptionMusic,
		s_GameRuntimeReport_PSP.iOptionSpeech,
		s_GameRuntimeReport_PSP.bOptionInverted,
		s_GameRuntimeReport_PSP.fOptionSensitivity,
		s_GameRuntimeReport_PSP.bMenuAudioReady,
		s_GameRuntimeReport_PSP.iMenuAudioLastCue,
		s_GameRuntimeReport_PSP.uiMenuAudioCueCount,
		s_GameRuntimeReport_PSP.uiMenuAudioVOCueCount,
		s_GameRuntimeReport_PSP.uiMenuAudioNonSilentBlocks,
		s_GameRuntimeReport_PSP.bMenuMusicReady,
		s_GameRuntimeReport_PSP.iMenuMusicPositionMs,
		s_GameRuntimeReport_PSP.uiMenuMusicLoops,
		s_GameRuntimeReport_PSP.uiMenuMusicUnderruns,
		s_GameRuntimeReport_PSP.uiMenuMusicGain
	);

	if ( iLength <= 0 )
		return;

	const TINT iHandle = sceIoOpen(
		"openbarnyard_psp_game.log",
		PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC,
		0777
	);
	if ( iHandle < 0 )
		return;

	const TSIZE uiLength = TMath::Min<TSIZE>( TSIZE( iLength ), TARRAYSIZE( s_aReportBuffer_PSP ) - 1 );
	sceIoWrite( iHandle, s_aReportBuffer_PSP, uiLength );
	sceIoClose( iHandle );
}
