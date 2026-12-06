#pragma once

#include "GameInterface/AGameState.h"
#include "AApplePieQuest_PSP.h"
#include "AItemCountHudElement_PSP.h"
#include "AMilkSquirtProjectileLauncher_PSP.h"
#include "AOtisPestSquirt_PSP.h"
#include "ARecipeRock_PSP.h"
#include "ASpeechSeqActivity_PSP.h"
#include "AShadowManager_PSP.h"
#include "ASimAnimal_PSP.h"
#include "ASimPlayer_PSP.h"
#include "ATerrainCollision_PSP.h"
#include "AWindmillHelper_PSP.h"

class ASimState_PSP : public AGameState
{
	TDECLARE_CLASS( ASimState_PSP, AGameState );

public:
	TBOOL Create( TUINT a_uiGender, TUINT a_uiCostume );
	void ReturnToFrontend();
	void OnActivate() override;
	void OnDeactivate() override;
	void OnRemoval() override;
	TBOOL OnUpdate( TFLOAT a_fDeltaTime ) override;
	void OnRender( TFLOAT a_fDeltaTime ) override;
	TBOOL ProcessCommand( AInputCommand a_eCommand, const Toshi::TInputInterface::InputEvent* a_pEvent, TBOOL& a_rStopEvents ) override;

private:
	static constexpr TFLOAT CAMERA_DISTANCE = 5.0f;

	struct TerrainRow
	{
		TUINT32 uiSection;
		TUINT32 uiCollisionMask;
		TCHAR szName[ 24 ];
	};

	struct SavedSpeaker
	{
		Toshi::TVector4 vPosition;
		Toshi::TVector4 vFacing;
	};

	TBOOL LoadTerrainRows();
	TBOOL UpdateTerrainRow( const Toshi::TVector4& a_rCameraPosition );
	void UpdateCamera( const Toshi::TVector4& a_rPlayerPosition, TFLOAT a_fDeltaTime, TBOOL a_bPlayerMoved );
	void UpdateSpeechStaging( TBOOL a_bWasStaged );
	void StageSpeechActors();
	void RestoreSpeechActors();
	void CompleteMilesQuest();
	void AdvanceQuestTier();
	void ShowSunglassesReward();
	TBOOL StartQuestOffer();
	void UpdateQuestOffer();
	TBOOL IsOtisQuestActive() const;
	Toshi::TRenderCamera_PSP GetRenderCamera() const;

	Toshi::TSkinLighting_PSP m_Lighting;
	ASimPlayer_PSP m_Player;
	ASimAnimal_PSP m_Miles;
	ASimAnimal_PSP m_aQuestAnimals[ ASpeechSeqActivity_PSP::MAX_TIER_ANIMALS ];
	ASpeechSeqActivity_PSP m_SpeechSequence;
	ARecipeRock_PSP m_RecipeRocks;
	AApplePieQuest_PSP m_ApplePie;
	AMilkSquirtProjectileLauncher_PSP m_MilkSquirt;
	AOtisPestSquirt_PSP m_OtisPestSquirt;
	AItemCountHudElement_PSP m_QuestItemCounter;
	ASimAnimal_PSP* m_pSpeakingAnimal = TNULL;
	SavedSpeaker m_SavedPlayer;
	SavedSpeaker m_SavedNPC;
	AShadowManager_PSP m_Shadows;
	AWindmillHelper_PSP m_WindmillHelper;
	AShadowManager_PSP::Shadow m_PlayerShadow;
	AShadowManager_PSP::Shadow m_MilesShadow;
	AShadowManager_PSP::Shadow m_aQuestShadows[ ASpeechSeqActivity_PSP::MAX_TIER_ANIMALS ];
	ATerrainCollision_PSP m_TerrainCollision;
	Toshi::TRenderCamera_PSP m_Camera;
	Toshi::TVector3 m_vCameraOrbitPosition;
	TFLOAT m_fCameraDistance = CAMERA_DISTANCE;
	TFLOAT m_fCameraTargetDistance = CAMERA_DISTANCE;
	Toshi::TVector2 m_vStick = Toshi::TVector2::VEC_ZERO;
	TerrainRow m_aTerrainRows[ ATerrainCollision_PSP::MAX_CATALOG_CELLS ] = {};
	TUINT m_uiTerrainRowCount = 0;
	TUINT m_uiTerrainRow = 0;
	TUINT m_uiStoryTier = 1;
	TUINT m_uiLoadingPictures = BITFLAG( 0 ); // How to Move is available when a new game starts.
	TUINT m_uiNumQuestAnimals = 0;
	TUINT m_uiQuestAssignedMask = 0;
	TUINT m_uiQuestCompletedMask = 0;
	TUINT m_uiPigQuestBit = 0;
	TINT m_iQuestOffer = -1;
	TUINT m_uiQuestReply = 0;
	TBOOL m_bKitchenStickHeld = TFALSE;
	TBOOL m_bCheckedNextTier = TFALSE;
	TBOOL m_bHasSunglasses = TFALSE;
	TBOOL m_bSunglassesRewardPending = TFALSE;
	TBOOL m_bSquirtEnabled = TFALSE;
	TCHAR m_aszQuestAnimals[ ASpeechSeqActivity_PSP::MAX_TIER_ANIMALS ][ 16 ] = {};
	TINT m_iRejectedTerrainSection = -1;
};
