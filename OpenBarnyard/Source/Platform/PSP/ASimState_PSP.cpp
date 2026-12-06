#include "pch.h"
#include "ASimState_PSP.h"
#include "AGameRuntimeReport_PSP.h"
#include "ARenderer_PSP.h"
#include "GameInterface/AFrontEndMainMenuState2.h"
#include "GameInterface/AGameStateController.h"
#include "GameInterface/AMessagePopupState.h"
#include "Locale/ALocaleManager.h"

#include <File/TFile.h>
#include <Math/TMathInline.h>
#include <Toshi/TStringManager.h>

TOSHI_NAMESPACE_USING

TDEFINE_CLASS( ASimState_PSP );

static constexpr TCHAR s_szSimTerrainRows_PSP[] = "local:Data/Terrain/EnvMain/rows.psvs";
static constexpr TCHAR s_szSimLighting_PSP[] = "local:Data/Terrain/EnvMain/Sky/light.pslt";
static constexpr TCHAR s_szMilesWelcomeRoot_PSP[] = "local:Data/Interactions/MilesWelcome";
static constexpr TFLOAT s_fQuestInteractionRange_PSP = 2.5f;

static TBOOL AReadSimLighting_PSP( TSkinLighting_PSP& a_rLighting, TBOOL& a_rHasLighting )
{
	a_rHasLighting = TFALSE;
	TFile* pFile = TFile::Create( s_szSimLighting_PSP, TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TTRUE;

	TUINT32 aHeader[ 2 ];
	TFLOAT aValues[ 9 ];
	const TBOOL bRead = pFile->GetSize() == sizeof( aHeader ) + sizeof( aValues ) &&
	                    pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	                    aHeader[ 0 ] == 0x544c5350 && aHeader[ 1 ] == 1 &&
	                    pFile->Read( aValues, sizeof( aValues ) ) == sizeof( aValues );
	pFile->Destroy();
	if ( !bRead )
		return TFALSE;

	a_rLighting.vDirection.Set( aValues[ 0 ], aValues[ 1 ], aValues[ 2 ] );
	const TFLOAT fDirectionLengthSq = TVector3::DotProduct( a_rLighting.vDirection, a_rLighting.vDirection );
	if ( !( fDirectionLengthSq >= 0.99f && fDirectionLengthSq <= 1.01f ) )
		return TFALSE;
	for ( TSIZE i = 3; i < TARRAYSIZE( aValues ); i++ )
	{
		if ( !( aValues[ i ] >= 0.0f && aValues[ i ] <= 1.0f ) )
			return TFALSE;
	}
	a_rLighting.vAmbientColour.Set( aValues[ 3 ], aValues[ 4 ], aValues[ 5 ] );
	a_rLighting.vLightColour.Set( aValues[ 6 ], aValues[ 7 ], aValues[ 8 ] );
	a_rHasLighting = TTRUE;
	return TTRUE;
}

static TBOOL AIsSimTerrainRowName_PSP( const TCHAR* a_szName, TSIZE a_uiCapacity )
{
	for ( TSIZE i = 0; i < a_uiCapacity; i++ )
	{
		const TCHAR c = a_szName[ i ];
		if ( c == '\0' )
			return i != 0;
		if ( !( ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' ) || c == '_' ) )
			return TFALSE;
	}
	return TFALSE;
}

TBOOL ASimState_PSP::LoadTerrainRows()
{
	TFile* pFile = TFile::Create( s_szSimTerrainRows_PSP, TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TTRUE;

	static_assert( sizeof( TerrainRow ) == 32 );
	TUINT32 aHeader[ 3 ];
	TBOOL bRead = pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	              aHeader[ 0 ] == 0x53565350 && aHeader[ 1 ] == 1 &&
	              aHeader[ 2 ] > 0 && aHeader[ 2 ] <= TARRAYSIZE( m_aTerrainRows );
	if ( bRead )
	{
		const TSIZE uiBytes = aHeader[ 2 ] * sizeof( TerrainRow );
		bRead = pFile->GetSize() == sizeof( aHeader ) + uiBytes &&
		        pFile->Read( m_aTerrainRows, uiBytes ) == uiBytes;
	}
	pFile->Destroy();
	if ( !bRead )
		return TFALSE;

	const TUINT uiCatalogMask = m_TerrainCollision.GetCatalogMask();
	TUINT uiSeen = 0;
	for ( TUINT i = 0; i < aHeader[ 2 ]; i++ )
	{
		const TerrainRow& rRow = m_aTerrainRows[ i ];
		if ( rRow.uiSection >= ATerrainCollision_PSP::MAX_CATALOG_CELLS || ( rRow.uiCollisionMask & ~uiCatalogMask ) != 0 ||
		     !AIsSimTerrainRowName_PSP( rRow.szName, sizeof( rRow.szName ) ) )
			return TFALSE;
		const TUINT uiBit = 1U << rRow.uiSection;
		if ( ( rRow.uiCollisionMask & uiBit ) == 0 || ( uiSeen & uiBit ) != 0 )
			return TFALSE;
		uiSeen |= uiBit;
	}
	if ( TStringManager::String8Compare( m_aTerrainRows[ 0 ].szName, "Barn" ) != 0 ||
	     m_aTerrainRows[ 0 ].uiCollisionMask != m_TerrainCollision.GetActivePackMask() )
		return TFALSE;
	m_uiTerrainRowCount = aHeader[ 2 ];
	return TTRUE;
}

TBOOL ASimState_PSP::UpdateTerrainRow( const TVector4& a_rCameraPosition )
{
	if ( m_uiTerrainRowCount < 2 )
		return TFALSE;
	const TerrainRow& rCurrent = m_aTerrainRows[ m_uiTerrainRow ];
	const TINT iSection = m_TerrainCollision.FindSection( a_rCameraPosition, rCurrent.uiSection );
	if ( iSection < 0 || iSection == TINT( rCurrent.uiSection ) )
	{
		m_iRejectedTerrainSection = -1;
		return TFALSE;
	}
	if ( iSection == m_iRejectedTerrainSection )
		return TFALSE;
	for ( TUINT i = 0; i < m_uiTerrainRowCount; i++ )
	{
		const TerrainRow& rNext = m_aTerrainRows[ i ];
		if ( TINT( rNext.uiSection ) != iSection )
			continue;
		AGameRuntimeReport_PSP& rReport = AGetGameRuntimeReport_PSP();
		const TBOOL bCollisionReady = m_TerrainCollision.ActivatePacks( rNext.uiCollisionMask );
		// Each row uses the same render heap. Release the previous row before loading the next.
		if ( !bCollisionReady || !ALoadSimTerrainRow_PSP( rNext.szName ) )
		{
			m_iRejectedTerrainSection = iSection;
			rReport.uiSimTerrainSwapFailures++;
			const TBOOL bRestored = bCollisionReady ?
			    m_TerrainCollision.ActivatePacks( rCurrent.uiCollisionMask ) && ALoadSimTerrainRow_PSP( rCurrent.szName ) :
			    m_TerrainCollision.GetActivePackMask() == rCurrent.uiCollisionMask;
			if ( bRestored )
				ASetGameRuntimeFailedPath_PSP( "" );
			else
			{
				m_uiTerrainRowCount = 0;
				if ( m_TerrainCollision.GetActivePackMask() != rCurrent.uiCollisionMask )
					ASetGameRuntimeFailedPath_PSP( m_TerrainCollision.GetFailedPath() );
				ASetGameRuntimePhase_PSP( "sim-world-failed" );
			}
			return TFALSE;
		}
		m_uiTerrainRow = i;
		m_iRejectedTerrainSection = -1;
		rReport.uiSimTerrainCollisionMask = rNext.uiCollisionMask;
		rReport.uiSimTerrainSwaps++;
		TStringManager::String8Copy( rReport.szSimTerrainRow, rNext.szName, sizeof( rReport.szSimTerrainRow ) );
		return TTRUE;
	}
	return TFALSE;
}

void ASimState_PSP::UpdateCamera( const TVector4& a_rPlayerPosition, TFLOAT a_fDeltaTime, TBOOL a_bPlayerMoved )
{
	if ( !a_bPlayerMoved && m_fCameraDistance == m_fCameraTargetDistance )
		return;
	const TVector4 vPivot( a_rPlayerPosition.x, a_rPlayerPosition.y - 1.7f, a_rPlayerPosition.z, 1.0f );
	// AGTAStyleCameraHelper keeps the default orbit separate from the camera that is moved in.
	TVector4 vBackward( m_vCameraOrbitPosition.x - vPivot.x, 0.0f, m_vCameraOrbitPosition.z - vPivot.z, 0.0f );
	vBackward.NormaliseXZ();
	vBackward.y = -TMath::ATan( TMath::DegToRad( 11.0f ) );
	vBackward.Normalise();
	if ( a_bPlayerMoved )
	{
		m_vCameraOrbitPosition.Set( vPivot.x + vBackward.x * CAMERA_DISTANCE, vPivot.y + vBackward.y * CAMERA_DISTANCE,
		                           vPivot.z + vBackward.z * CAMERA_DISTANCE );
		m_fCameraTargetDistance = m_TerrainCollision.GetCameraDistance( vPivot, vBackward, CAMERA_DISTANCE );
	}
	// Clamp to a new obstruction immediately and move out at the retail maximum recovery speed.
	m_fCameraDistance = TMath::Min( m_fCameraTargetDistance, m_fCameraDistance + TMath::Max( a_fDeltaTime, 0.0f ) * 3.0f );
	// TRenderCamera_PSP stores the inverse of visual up, like the converted retail cameras.
	TVector3 vUp( -vBackward.x * vBackward.y, 1.0f - vBackward.y * vBackward.y, -vBackward.z * vBackward.y );
	vUp.Normalize();
	m_Camera = {
		{ vPivot.x + vBackward.x * m_fCameraDistance, vPivot.y + vBackward.y * m_fCameraDistance, vPivot.z + vBackward.z * m_fCameraDistance },
		{ -vBackward.x, -vBackward.y, -vBackward.z },
		{ vUp.x, vUp.y, vUp.z },
		m_Camera.fFOV,
		TMath::Min( 1.0f, TMath::Max( 0.05f, 0.25f * m_fCameraDistance ) ),
	};
}

void ASimState_PSP::UpdateSpeechStaging( TBOOL a_bWasStaged )
{
	const TBOOL bIsStaged = m_SpeechSequence.UsesStaging();
	if ( bIsStaged && !a_bWasStaged )
		StageSpeechActors();
	else if ( a_bWasStaged && !bIsStaged )
		RestoreSpeechActors();
}

void ASimState_PSP::StageSpeechActors()
{
	const ASpeechSeqActivity_PSP::Staging* pStaging = m_SpeechSequence.GetStaging();
	if ( pStaging == TNULL )
		return;

	m_SavedPlayer = { m_Player.GetPosition(), m_Player.GetFacing() };
	m_SavedNPC = { m_pSpeakingAnimal->GetPosition(), m_pSpeakingAnimal->GetFacing() };

	TVector4 vPlayer( pStaging->vPlayer );
	const TVector4 vNPC( pStaging->vNPC );
	TVector4 vFacing = vNPC - vPlayer;
	vFacing.y = 0.0f;
	vFacing.NormaliseXZ();

	// ASpeechSeqActivity settles the player onto terrain from the rig's first spot.
	const TFLOAT fRayOrigin = vPlayer.y - 1.5f;
	TFLOAT fDistance = 40.0f;
	if ( m_TerrainCollision.CollideVertical( vPlayer.x, vPlayer.z, fRayOrigin, TTRUE, fDistance ) )
		vPlayer.y = fRayOrigin + fDistance * 0.9f;

	m_Player.SetPlacement( vPlayer, vFacing );
	m_pSpeakingAnimal->SetPlacement( vNPC, vFacing * -1.0f );
}

void ASimState_PSP::RestoreSpeechActors()
{
	if ( m_SpeechSequence.GetStaging() == TNULL )
		return;

	m_Player.SetPlacement( m_SavedPlayer.vPosition, m_SavedPlayer.vFacing );
	m_pSpeakingAnimal->SetPlacement( m_SavedNPC.vPosition, m_SavedNPC.vFacing );
}

void ASimState_PSP::CompleteMilesQuest()
{
	const auto* pCompletion = m_SpeechSequence.GetCompletion();
	if ( pCompletion == TNULL || m_uiStoryTier != 1 || !m_SpeechSequence.HasReachedCompletion() )
		return;

	m_uiLoadingPictures |= pCompletion->uiLoadingPictureMask;
	m_uiStoryTier = pCompletion->uiNextTier;
	m_uiNumQuestAnimals = pCompletion->uiNumAnimals;
	m_Miles.Unload();

	AGameRuntimeReport_PSP& rReport = AGetGameRuntimeReport_PSP();
	rReport.bSimMilesLoaded = rReport.bSimMilesLighting = TFALSE;
	rReport.uiSimStoryTier = m_uiStoryTier;
	rReport.uiSimLoadingPictures = m_uiLoadingPictures;
	rReport.uiSimQuestAnimals = m_uiNumQuestAnimals;
}

static TBOOL AIsQuestGiverName_PSP( const TCHAR ( &a_rName )[ 16 ] )
{
	for ( TUINT i = 0; i < TARRAYSIZE( a_rName ); i++ )
	{
		const TCHAR c = a_rName[ i ];
		if ( c == '\0' )
			return i > 0;
		if ( !( ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) || c == '_' ) )
			return TFALSE;
	}
	return TFALSE;
}

void ASimState_PSP::AdvanceQuestTier()
{
	if ( m_uiNumQuestAnimals == 0 || m_bCheckedNextTier || m_SpeechSequence.IsActive() ||
	     m_uiQuestCompletedMask != BITFLAG( m_uiNumQuestAnimals ) - 1 )
		return;

	m_bCheckedNextTier = TTRUE;
	const TUINT uiTier = m_uiStoryTier + 1;
	TCHAR szPath[ 64 ];
	TStringManager::String8Format( szPath, TARRAYSIZE( szPath ), "local:Data/Interactions/Tier%u/tier.psqt", uiTier );
	TFile* pFile = TFile::Create( szPath, TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return;
	TUINT32 aHeader[ 3 ];
	TCHAR aszNames[ ASpeechSeqActivity_PSP::MAX_TIER_ANIMALS ][ 16 ];
	const TBOOL bRead = pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) && aHeader[ 0 ] == 0x54515350 &&
	                    aHeader[ 1 ] == 1 && aHeader[ 2 ] > 0 && aHeader[ 2 ] <= TARRAYSIZE( aszNames ) &&
	                    pFile->GetSize() == sizeof( aHeader ) + aHeader[ 2 ] * sizeof( aszNames[ 0 ] ) &&
	                    pFile->Read( aszNames, aHeader[ 2 ] * sizeof( aszNames[ 0 ] ) ) == aHeader[ 2 ] * sizeof( aszNames[ 0 ] );
	pFile->Destroy();
	if ( !bRead )
	{
		ASetGameRuntimeFailedPath_PSP( szPath );
		return;
	}
	for ( TUINT i = 0; i < aHeader[ 2 ]; i++ )
	{
		if ( !AIsQuestGiverName_PSP( aszNames[ i ] ) )
		{
			ASetGameRuntimeFailedPath_PSP( szPath );
			return;
		}
		TStringManager::String8Format( szPath, TARRAYSIZE( szPath ), "local:Data/Interactions/Tier%u/%s/dialogue.psmw", uiTier, aszNames[ i ] );
		TFile* pOfferFile = TFile::Create( szPath, TFILEMODE_READ | TFILEMODE_NOBUFFER );
		if ( pOfferFile == TNULL )
		{
			ASetGameRuntimeFailedPath_PSP( szPath );
			return;
		}
		pOfferFile->Destroy();
	}

	if ( uiTier == 4 && ( !m_OtisPestSquirt.Load() ||
	     !m_QuestItemCounter.LoadSquirtCounter( m_OtisPestSquirt.GetIconWidth(), m_OtisPestSquirt.GetIconHeight(), m_OtisPestSquirt.GetRequired() ) ) )
	{
		m_OtisPestSquirt.Unload();
		ASetGameRuntimeFailedPath_PSP( AOtisPestSquirt_PSP::GetDataPath() );
		return;
	}
	for ( ASimAnimal_PSP& rAnimal : m_aQuestAnimals )
		rAnimal.Unload();
	for ( TUINT i = 0; i < aHeader[ 2 ]; i++ )
	{
		ASimAnimal_PSP& rAnimal = m_aQuestAnimals[ i ];
		if ( !rAnimal.Load( aszNames[ i ], uiTier, TNULL ) )
		{
			ASetGameRuntimeFailedPath_PSP( rAnimal.GetFailedPath() );
			for ( TUINT j = 0; j < i; j++ )
				m_aQuestAnimals[ j ].Unload();
			return;
		}
		TStringManager::String8Copy( m_aszQuestAnimals[ i ], aszNames[ i ], sizeof( aszNames[ i ] ) );
		m_aQuestShadows[ i ] = {};
	}

	m_SpeechSequence.Close();
	m_pSpeakingAnimal = TNULL;
	m_iQuestOffer = -1;
	m_uiQuestReply = 0;
	m_uiStoryTier = uiTier;
	m_uiNumQuestAnimals = aHeader[ 2 ];
	m_uiQuestAssignedMask = m_uiQuestCompletedMask = m_uiPigQuestBit = 0;
	m_bCheckedNextTier = TFALSE;
}

void ASimState_PSP::ShowSunglassesReward()
{
	m_bSunglassesRewardPending = TFALSE;
	auto* pLocale = ALocaleManager::Interface();
	auto* pReward = new AMessagePopupState( pLocale->GetString( 326 ), pLocale->GetString( 368 ), TPString8(), TTRUE,
	                                        AInputCommand_OK, AInputCommand_Empty, AInputCommand_Empty, AInputCommand_Empty,
	                                        TFALSE, 60.0f, 0 );
	AGameStateController::GetSingleton()->PushState( pReward );
}

TBOOL ASimState_PSP::StartQuestOffer()
{
	TINT iClosest = -1;
	TUINT uiReply = 0;
	TFLOAT fClosestDistanceSq = s_fQuestInteractionRange_PSP * s_fQuestInteractionRange_PSP;
	for ( TUINT i = 0; i < m_uiNumQuestAnimals; i++ )
	{
		const ASimAnimal_PSP& rAnimal = m_aQuestAnimals[ i ];
		if ( !rAnimal.IsLoaded() || ( m_uiQuestCompletedMask & BITFLAG( i ) ) != 0 )
			continue;
		const TBOOL bAssigned = ( m_uiQuestAssignedMask & BITFLAG( i ) ) != 0;
		TUINT uiAnimalReply = 0;
		if ( bAssigned && ( m_uiPigQuestBit & BITFLAG( i ) ) != 0 )
			uiAnimalReply = m_RecipeRocks.GetAcknowledgedElement() ? m_ApplePie.SelectReply() : m_RecipeRocks.GetReply();
		else if ( bAssigned && IsOtisQuestActive() )
			uiAnimalReply = m_OtisPestSquirt.GetReply();
		if ( bAssigned && uiAnimalReply == 0 )
			continue;
		const TFLOAT fDistanceSq = TVector4::DistanceSq( m_Player.GetPosition(), rAnimal.GetPosition() );
		if ( fDistanceSq < fClosestDistanceSq )
		{
			iClosest = i;
			uiReply = uiAnimalReply;
			fClosestDistanceSq = fDistanceSq;
		}
	}
	if ( iClosest < 0 )
		return TFALSE;

	TCHAR szRoot[ 72 ];
	if ( uiReply != 0 )
		TStringManager::String8Format( szRoot, TARRAYSIZE( szRoot ), "local:Data/Interactions/Tier%u/%s/%u",
		                             m_uiStoryTier, m_aszQuestAnimals[ iClosest ], uiReply );
	else
		TStringManager::String8Format( szRoot, TARRAYSIZE( szRoot ), "local:Data/Interactions/Tier%u/%s",
		                             m_uiStoryTier, m_aszQuestAnimals[ iClosest ] );
	const TUINT uiSpeaker = IsOtisQuestActive() ? m_OtisPestSquirt.GetSpeakerMessage() : m_RecipeRocks.GetSpeakerMessage();
	const TBOOL bLoaded = uiReply != 0 ? m_SpeechSequence.Load( szRoot, uiSpeaker ) :
	                                    m_SpeechSequence.Load( szRoot );
	if ( !bLoaded )
	{
		ASetGameRuntimeFailedPath_PSP( szRoot );
		return TFALSE;
	}
	if ( ( uiReply == 0 && m_SpeechSequence.GetOffer() == TNULL ) || !m_SpeechSequence.Interact( TTRUE ) )
		return TFALSE;

	m_iQuestOffer = iClosest;
	m_uiQuestReply = uiReply;
	m_pSpeakingAnimal = &m_aQuestAnimals[ iClosest ];
	return TTRUE;
}

void ASimState_PSP::UpdateQuestOffer()
{
	if ( m_uiQuestReply )
	{
		const TUINT uiPoint = m_SpeechSequence.GetQuestPoint();
		if ( m_uiStoryTier == 4 )
		{
			if ( IsOtisQuestActive() && m_uiQuestReply == m_OtisPestSquirt.GetSuccessReply() &&
			     uiPoint == ASpeechSeqActivity_PSP::QUEST_POINT_COMPLETE )
				m_uiQuestCompletedMask |= BITFLAG( m_iQuestOffer );
			return;
		}
		if ( !m_RecipeRocks.GetAcknowledgedElement() && uiPoint == ASpeechSeqActivity_PSP::QUEST_POINT_EXIT_OUT &&
		     m_uiQuestReply == m_RecipeRocks.GetReply() )
			m_RecipeRocks.AcknowledgeRecipe();
		if ( m_ApplePie.UpdateReply( m_uiQuestReply, uiPoint ) )
			m_uiQuestCompletedMask |= m_uiPigQuestBit;
		return;
	}
	const auto* pOffer = m_SpeechSequence.GetOffer();
	if ( pOffer == TNULL || m_iQuestOffer < 0 )
		return;
	const TUINT32 uiPoint = m_SpeechSequence.GetQuestPoint();
	const TUINT uiQuestBit = BITFLAG( m_iQuestOffer );
	if ( uiPoint == ASpeechSeqActivity_PSP::QUEST_POINT_NONE )
		return;
	const auto& rEffects = m_SpeechSequence.GetOfferEffects();
	if ( uiPoint == rEffects.uiSunglassesPoint && !m_bHasSunglasses )
	{
		m_bHasSunglasses = m_bSunglassesRewardPending = TTRUE;
		m_uiLoadingPictures |= BITFLAG( 12 ); // AGiftActivity's sunglasses instruction.
	}
	if ( uiPoint == rEffects.uiEnableSquirtPoint && !m_bSquirtEnabled )
	{
		m_bSquirtEnabled = TTRUE;
		if ( !m_MilkSquirt.Load() )
			ASetGameRuntimeFailedPath_PSP( AMilkSquirtProjectileLauncher_PSP::GetDataPath() );
	}
	if ( uiPoint >= pOffer->uiAssignPoint )
	{
		if ( m_uiStoryTier == 4 && ( m_uiQuestAssignedMask & uiQuestBit ) == 0 )
			m_OtisPestSquirt.Begin();
		m_uiQuestAssignedMask |= uiQuestBit;
	}
	if ( pOffer->uiCompletePoint != ASpeechSeqActivity_PSP::QUEST_POINT_NONE && uiPoint >= pOffer->uiCompletePoint &&
	     ( m_uiQuestCompletedMask & uiQuestBit ) == 0 )
	{
		m_uiQuestCompletedMask |= uiQuestBit;
		m_aQuestAnimals[ m_iQuestOffer ].Unload();
	}
}

TBOOL ASimState_PSP::IsOtisQuestActive() const
{
	return m_uiStoryTier == 4 && m_OtisPestSquirt.IsLoaded() && m_uiQuestAssignedMask != 0 && m_uiQuestCompletedMask == 0;
}

TRenderCamera_PSP ASimState_PSP::GetRenderCamera() const
{
	if ( !m_SpeechSequence.UsesStaging() )
		return m_Camera;

	const auto& rCamera = m_SpeechSequence.GetActiveCamera();
	TVector3 vDirection = rCamera.vTarget - rCamera.vPosition;
	vDirection.Normalize();
	TVector3 vUp( -vDirection.x * vDirection.y, 1.0f - vDirection.y * vDirection.y, -vDirection.z * vDirection.y );
	vUp.Normalize();
	return {
		{ rCamera.vPosition.x, rCamera.vPosition.y, rCamera.vPosition.z },
		{ vDirection.x, vDirection.y, vDirection.z },
		{ vUp.x, vUp.y, vUp.z },
		m_Camera.fFOV,
		m_Camera.fNear,
	};
}

TBOOL ASimState_PSP::Create( TUINT a_uiGender, TUINT a_uiCostume )
{
	AGameRuntimeReport_PSP& rReport = AGetGameRuntimeReport_PSP();
	rReport.bNewGameSimStartReady = AReadSimStart_PSP( rReport.oNewGameSimStart, m_TerrainCollision );
	rReport.uiNewGameSimCollisionPacks = m_TerrainCollision.GetPackCount();
	rReport.uiNewGameSimCollisionTriangles = m_TerrainCollision.GetTriangleCount();
	if ( !rReport.bNewGameSimStartReady )
		return TFALSE;
	if ( !LoadTerrainRows() )
	{
		ASetGameRuntimeFailedPath_PSP( s_szSimTerrainRows_PSP );
		return TFALSE;
	}
	if ( !m_SpeechSequence.Load( s_szMilesWelcomeRoot_PSP ) )
	{
		ASetGameRuntimeFailedPath_PSP( "local:Data/Interactions/MilesWelcome/dialogue.psmw" );
		return TFALSE;
	}
	if ( !m_RecipeRocks.Load() )
	{
		ASetGameRuntimeFailedPath_PSP( ARecipeRock_PSP::GetDataPath() );
		return TFALSE;
	}
	if ( !m_ApplePie.Load() )
	{
		ASetGameRuntimeFailedPath_PSP( AApplePieQuest_PSP::GetDataPath() );
		return TFALSE;
	}
	if ( !m_QuestItemCounter.Load() )
	{
		ASetGameRuntimeFailedPath_PSP( AItemCountHudElement_PSP::GetDataPath() );
		return TFALSE;
	}
	const ASimStart_PSP& rStart = rReport.oNewGameSimStart;
	const TFLOAT fAspect = TFLOAT( TRenderInterface_PSP::SCREEN_WIDTH ) / TRenderInterface_PSP::SCREEN_HEIGHT;
	m_Camera.fFOV = TMath::ATan( TMath::Tan( TMath::DegToRad( 30.0f ) ) / fAspect ) * ( 360.0f / TMath::PI );
	m_vCameraOrbitPosition.Set( rStart.vPosition.x - rStart.vFacing.x * CAMERA_DISTANCE, rStart.vPosition.y,
	                           rStart.vPosition.z - rStart.vFacing.z * CAMERA_DISTANCE );
	UpdateCamera( rStart.vPosition, 0.0f, TTRUE );
	TBOOL bHasLighting;
	if ( !AReadSimLighting_PSP( m_Lighting, bHasLighting ) )
	{
		ASetGameRuntimeFailedPath_PSP( s_szSimLighting_PSP );
		return TFALSE;
	}
	const TSkinLighting_PSP* pLighting = bHasLighting ? &m_Lighting : TNULL;
	if ( !m_Player.Load( rReport.oNewGameSimStart, a_uiGender, a_uiCostume, pLighting ) )
	{
		ASetGameRuntimeFailedPath_PSP( m_Player.GetFailedPath() );
		return TFALSE;
	}
	if ( !m_Miles.Load( "miles", 1, pLighting ) )
	{
		ASetGameRuntimeFailedPath_PSP( m_Miles.GetFailedPath() );
		m_Player.Unload();
		return TFALSE;
	}
	if ( const auto* pCompletion = m_SpeechSequence.GetCompletion() )
	{
		for ( TUINT i = 0; i < pCompletion->uiNumAnimals; i++ )
		{
			ASimAnimal_PSP& rAnimal = m_aQuestAnimals[ i ];
			if ( !rAnimal.Load( pCompletion->aszAnimals[ i ], pCompletion->uiNextTier, TNULL ) )
			{
				ASetGameRuntimeFailedPath_PSP( rAnimal.GetFailedPath() );
				return TFALSE;
			}
			TStringManager::String8Copy( m_aszQuestAnimals[ i ], pCompletion->aszAnimals[ i ], TARRAYSIZE( m_aszQuestAnimals[ i ] ) );
			if ( TStringManager::String8Compare( m_aszQuestAnimals[ i ], "pig" ) == 0 )
				m_uiPigQuestBit = BITFLAG( i );
		}
	}
	if ( !m_Shadows.Load() )
	{
		ASetGameRuntimeFailedPath_PSP( m_Shadows.GetFailedPath() );
		m_Miles.Unload();
		m_Player.Unload();
		return TFALSE;
	}
	if ( !ALoadSimWorld_PSP() )
	{
		m_Shadows.Unload();
		m_Miles.Unload();
		m_Player.Unload();
		return TFALSE;
	}
	const auto eLanguage = ALocaleManager::Interface()->GetLanguage();
	if ( !m_WindmillHelper.Load( eLanguage == ALocaleManager::Lang_English || eLanguage == ALocaleManager::Lang_EnglishUK ) )
	{
		ASetGameRuntimeFailedPath_PSP( m_WindmillHelper.GetFailedPath() );
		AUnloadSimWorld_PSP();
		m_Shadows.Unload();
		m_Miles.Unload();
		m_Player.Unload();
		return TFALSE;
	}
	rReport.bSimPlayerSteering = m_Player.HasSteering();
	rReport.bSimMilesLoaded = m_Miles.IsLoaded();
	rReport.bSimPlayerLighting = m_Player.HasLighting();
	rReport.bSimMilesLighting = m_Miles.HasLighting();
	rReport.vSimMilesPosition = m_Miles.GetPosition();
	rReport.uiSimMilesDraws = rReport.uiSimMilesPoseUpdates = 0;
	rReport.uiSimMilesWelcomeLine = 0;
	rReport.uiSimStoryTier = m_uiStoryTier;
	rReport.uiSimLoadingPictures = m_uiLoadingPictures;
	rReport.uiSimQuestAnimals = 0;
	rReport.uiSimQuestAnimalDraws = 0;
	rReport.iSimQuestOffer = -1;
	rReport.uiSimQuestAssignedMask = rReport.uiSimQuestCompletedMask = rReport.uiSimQuestOfferLine = 0;
	rReport.uiSimRecipeRockDraws = rReport.uiSimPigQuestElement = 0;
	rReport.bSimRecipePage = rReport.bSimApplePieRecipe = TFALSE;
	rReport.uiSimApples = rReport.uiSimFlour = rReport.uiSimApplePies = rReport.uiSimSackCoins = 0;
	rReport.bSimKitchen = TFALSE;
	rReport.bSimSunglasses = rReport.bSimSquirtEnabled = TFALSE;
	rReport.uiSimMilkShots = rReport.uiSimMilkDraws = 0;
	rReport.uiSimSquirtedAnimals = rReport.uiSimSquirtRequired = rReport.uiSimFarmAnimalDraws = 0;
	rReport.uiSimShadowDraws = rReport.uiSimMarkerDraws = 0;
	rReport.uiSimFarmObjects = m_WindmillHelper.GetObjectCount();
	rReport.uiSimFarmDraws = 0;
	rReport.uiSimFarmCollisionTriangles = m_TerrainCollision.GetFarmTriangleCount();
	rReport.bSimFogActive = TFALSE;
	rReport.uiSimFrames = 0;
	rReport.uiSimUpdates = 0;
	rReport.vSimPlayerPosition = m_Player.GetPosition();
	rReport.fSimPlayerSpeed = 0.0f;
	rReport.uiSimPlayerMotion = 0;
	rReport.uiSimPlayerMotionMask = 0;
	rReport.uiSimTerrainContacts = 0;
	rReport.uiSimTerrainSlides = 0;
	rReport.uiSimTreeCapsules = m_TerrainCollision.GetTreeCapsuleCount();
	rReport.uiSimTreeContacts = 0;
	rReport.iSimTreeLastLocator = -1;
	rReport.uiSimTerrainCollisionMask = m_TerrainCollision.GetActivePackMask();
	rReport.uiSimCollisionResidentPacks = m_TerrainCollision.GetPackCount();
	rReport.uiSimCollisionResidentBytes = TUINT( m_TerrainCollision.GetResidentBytes() );
	rReport.uiSimCollisionPeakBytes = rReport.uiSimCollisionResidentBytes;
	rReport.uiSimTerrainSwaps = rReport.uiSimTerrainSwapFailures = 0;
	TStringManager::String8Copy( rReport.szSimTerrainRow, "Barn", sizeof( rReport.szSimTerrainRow ) );
	rReport.fSimCameraDistance = m_fCameraDistance;
	rReport.fSimCameraMinDistance = m_fCameraDistance;
	return TTRUE;
}

void ASimState_PSP::OnActivate()
{
	BaseClass::OnActivate();
	SetInputMap( TPString8( "NormalBarnyard" ) );
	ASetGameRuntimePhase_PSP( AGetGameRuntimeReport_PSP().uiSimFrames == 0 ? "sim-world-loading" : "sim-world-ready" );
}

void ASimState_PSP::OnDeactivate()
{
	m_QuestItemCounter.SetCount( AItemCountHudElement_PSP::NONE );
	BaseClass::OnDeactivate();
}

void ASimState_PSP::OnRemoval()
{
	m_SpeechSequence.Close();
	m_RecipeRocks.Unload();
	m_ApplePie.Unload();
	m_MilkSquirt.Unload();
	m_OtisPestSquirt.Unload();
	m_QuestItemCounter.Unload();
	m_WindmillHelper.Unload();
	m_Shadows.Unload();
	m_Miles.Unload();
	for ( ASimAnimal_PSP& rAnimal : m_aQuestAnimals )
		rAnimal.Unload();
	m_Player.Unload();
	m_TerrainCollision.Unload();
	AGameRuntimeReport_PSP& rReport = AGetGameRuntimeReport_PSP();
	rReport.uiSimTreeCapsules = 0;
	rReport.uiSimFarmObjects = rReport.uiSimFarmDraws = 0;
	rReport.uiSimFarmCollisionTriangles = 0;
	rReport.uiSimMilesWelcomeLine = 0;
	rReport.uiSimStoryTier = rReport.uiSimLoadingPictures = 0;
	rReport.uiSimQuestAnimals = rReport.uiSimQuestAnimalDraws = 0;
	rReport.iSimQuestOffer = -1;
	rReport.uiSimQuestAssignedMask = rReport.uiSimQuestCompletedMask = rReport.uiSimQuestOfferLine = 0;
	rReport.uiSimRecipeRockDraws = rReport.uiSimPigQuestElement = 0;
	rReport.bSimRecipePage = rReport.bSimApplePieRecipe = TFALSE;
	rReport.uiSimApples = rReport.uiSimFlour = rReport.uiSimApplePies = rReport.uiSimSackCoins = 0;
	rReport.bSimKitchen = TFALSE;
	rReport.bSimSunglasses = rReport.bSimSquirtEnabled = TFALSE;
	rReport.uiSimMilkShots = rReport.uiSimMilkDraws = 0;
	rReport.uiSimSquirtedAnimals = rReport.uiSimSquirtRequired = rReport.uiSimFarmAnimalDraws = 0;
	AUnloadSimWorld_PSP();
	BaseClass::OnRemoval();
}

TBOOL ASimState_PSP::OnUpdate( TFLOAT a_fDeltaTime )
{
	m_ApplePie.Update( a_fDeltaTime, m_TerrainCollision );
	if ( m_ApplePie.IsCooking() )
		return BaseClass::OnUpdate( a_fDeltaTime );

	const TBOOL bWasStaged = m_SpeechSequence.UsesStaging();
	const TBOOL bWasFading = m_SpeechSequence.IsFading();
	m_SpeechSequence.Update( a_fDeltaTime );
	UpdateSpeechStaging( bWasStaged );
	CompleteMilesQuest();
	UpdateQuestOffer();
	if ( ( m_uiQuestAssignedMask & m_uiPigQuestBit ) != 0 && ( m_uiQuestCompletedMask & m_uiPigQuestBit ) == 0 &&
	     !m_SpeechSequence.IsActive() && !m_RecipeRocks.IsPageOpen() )
	{
		if ( !m_RecipeRocks.GetAcknowledgedElement() )
			m_QuestItemCounter.SetCount( AItemCountHudElement_PSP::RECIPE_ROCK, m_RecipeRocks.HasRecipe() ? 1 : 0 );
		else if ( m_ApplePie.GetElement() < AApplePieQuest_PSP::APPLES )
			m_QuestItemCounter.SetCount( AItemCountHudElement_PSP::APPLE, m_ApplePie.GetApples() );
		else if ( m_ApplePie.GetElement() < AApplePieQuest_PSP::FLOUR )
			m_QuestItemCounter.SetCount( AItemCountHudElement_PSP::FLOUR, m_ApplePie.GetFlour() );
		else
			m_QuestItemCounter.SetCount( AItemCountHudElement_PSP::NONE );
	}
	else if ( IsOtisQuestActive() && !m_SpeechSequence.IsActive() && !m_RecipeRocks.IsPageOpen() )
		m_QuestItemCounter.SetCount( AItemCountHudElement_PSP::SQUIRTED, m_OtisPestSquirt.GetCount() );
	else
		m_QuestItemCounter.SetCount( AItemCountHudElement_PSP::NONE );
	if ( m_SpeechSequence.IsFading() )
	{
		AGameStateController::GetSingleton()->SetOverlayParams( OVERLAY_3, { TUINT8( m_SpeechSequence.GetFadeAlpha() * 255.0f ), 0, 0, 0 } );
		SetOverlay( OVERLAY_3 );
	}
	else if ( bWasFading )
		SetOverlay( OVERLAY_1 );
	if ( !m_SpeechSequence.IsActive() && m_bSunglassesRewardPending )
	{
		ShowSunglassesReward();
		return TTRUE;
	}
	AdvanceQuestTier();

	const TVector2 vStick = m_vStick;
	m_vStick = TVector2::VEC_ZERO;
	const TVector4 vPrevious = m_Player.GetPosition();
	if ( !m_Player.Update( a_fDeltaTime, vStick, m_Camera, m_TerrainCollision ) )
	{
		ASetGameRuntimeFailedPath_PSP( "envmain-player-pose" );
		ASetGameRuntimePhase_PSP( "sim-world-failed" );
	}
	const TVector4& rPosition = m_Player.GetPosition();
	if ( !m_SpeechSequence.IsActive() && !m_RecipeRocks.IsPageOpen() &&
	     m_ApplePie.CheckKitchenEntrance( rPosition, m_ApplePie.GetElement() >= AApplePieQuest_PSP::FLOUR ) )
	{
		m_Player.StopMovement();
		m_bKitchenStickHeld = TFALSE;
		m_QuestItemCounter.SetCount( AItemCountHudElement_PSP::NONE );
		return BaseClass::OnUpdate( a_fDeltaTime );
	}
	if ( !m_Miles.Update( a_fDeltaTime, rPosition ) )
	{
		ASetGameRuntimeFailedPath_PSP( "envmain-miles-pose" );
		ASetGameRuntimePhase_PSP( "sim-world-failed" );
	}
	if ( !m_SpeechSequence.UsesStaging() )
	{
		const TBOOL bPlayerMoved = rPosition.x != vPrevious.x || rPosition.y != vPrevious.y || rPosition.z != vPrevious.z;
		const TFLOAT fPreviousCameraDistance = m_fCameraDistance;
		UpdateCamera( rPosition, a_fDeltaTime, bPlayerMoved );
		if ( bPlayerMoved || m_fCameraDistance != fPreviousCameraDistance )
		{
			const TVector4 vCamera( m_Camera.aPosition[ 0 ], m_Camera.aPosition[ 1 ], m_Camera.aPosition[ 2 ], 1.0f );
			if ( UpdateTerrainRow( vCamera ) )
				UpdateCamera( rPosition, 0.0f, TTRUE );
		}
	}
	const TRenderCamera_PSP oCamera = GetRenderCamera();
	m_WindmillHelper.Update( oCamera, a_fDeltaTime );
	m_Shadows.Update( m_PlayerShadow, rPosition, m_Player.GetFacing(), m_TerrainCollision );
	if ( m_Miles.IsNearby() )
		m_Shadows.Update( m_MilesShadow, m_Miles.GetPosition(), m_Miles.GetFacing(), m_TerrainCollision );
	for ( TUINT i = 0; i < m_uiNumQuestAnimals; i++ )
	{
		ASimAnimal_PSP& rAnimal = m_aQuestAnimals[ i ];
		if ( !rAnimal.Update( a_fDeltaTime, rPosition ) )
		{
			ASetGameRuntimeFailedPath_PSP( "envmain-quest-animal-pose" );
			ASetGameRuntimePhase_PSP( "sim-world-failed" );
		}
		if ( rAnimal.IsNearby() )
			m_Shadows.Update( m_aQuestShadows[ i ], rAnimal.GetPosition(), rAnimal.GetFacing(), m_TerrainCollision );
	}
	if ( !m_OtisPestSquirt.Update( a_fDeltaTime, rPosition, m_TerrainCollision, m_Shadows ) )
		ASetGameRuntimeFailedPath_PSP( m_OtisPestSquirt.GetFailedPath() );
	AMilkSquirtProjectileLauncher_PSP::Target aTargets[ AOtisPestSquirt_PSP::MAX_RESIDENT ];
	const TUINT uiTargets = IsOtisQuestActive() && !m_SpeechSequence.IsActive() ? m_OtisPestSquirt.GetTargets( aTargets ) : 0;
	m_OtisPestSquirt.RecordHits( m_MilkSquirt.Update( a_fDeltaTime, m_Player, m_TerrainCollision, aTargets, uiTargets ) );
	AGameRuntimeReport_PSP& rReport = AGetGameRuntimeReport_PSP();
	rReport.uiSimUpdates++;
	rReport.uiSimMilesPoseUpdates = m_Miles.GetPoseUpdates();
	rReport.uiSimMilesWelcomeLine = m_pSpeakingAnimal == &m_Miles ? m_SpeechSequence.GetLine() : 0;
	rReport.uiSimQuestAssignedMask = m_uiQuestAssignedMask;
	rReport.uiSimQuestCompletedMask = m_uiQuestCompletedMask;
	rReport.uiSimStoryTier = m_uiStoryTier;
	rReport.uiSimQuestAnimals = m_uiNumQuestAnimals;
	rReport.uiSimLoadingPictures = m_uiLoadingPictures;
	const auto* pOffer = m_SpeechSequence.GetOffer();
	rReport.iSimQuestOffer = pOffer != TNULL && m_SpeechSequence.IsActive() ? TINT( pOffer->uiQuestIndex ) : -1;
	rReport.uiSimQuestOfferLine = pOffer != TNULL ? m_SpeechSequence.GetLine() : 0;
	rReport.bSimApplePieRecipe = m_RecipeRocks.HasRecipe();
	rReport.bSimRecipePage = m_RecipeRocks.IsPageOpen();
	rReport.uiSimPigQuestElement = TMath::Max( m_RecipeRocks.GetAcknowledgedElement(), m_ApplePie.GetElement() );
	rReport.vSimPlayerPosition = rPosition;
	rReport.vSimMilesPosition = m_Miles.GetPosition();
	rReport.vSimCameraPosition.Set( oCamera.aPosition[ 0 ], oCamera.aPosition[ 1 ], oCamera.aPosition[ 2 ], 1.0f );
	rReport.fSimPlayerSpeed = m_Player.GetMeasuredSpeed();
	rReport.uiSimPlayerMotion = m_Player.GetMotion();
	rReport.uiSimPlayerMotionMask |= 1U << rReport.uiSimPlayerMotion;
	rReport.uiSimTerrainContacts = m_Player.GetTerrainContactCount();
	rReport.uiSimTerrainSlides = m_Player.GetTerrainSlideCount();
	rReport.uiSimTreeContacts = m_Player.GetTreeContactCount();
	rReport.iSimTreeLastLocator = m_Player.GetLastTreeLocator();
	rReport.uiSimCollisionResidentPacks = m_TerrainCollision.GetPackCount();
	rReport.uiSimCollisionResidentBytes = TUINT( m_TerrainCollision.GetResidentBytes() );
	rReport.uiSimCollisionPeakBytes = TMath::Max( rReport.uiSimCollisionPeakBytes, rReport.uiSimCollisionResidentBytes );
	rReport.fSimCameraDistance = m_fCameraDistance;
	rReport.fSimCameraMinDistance = TMath::Min( rReport.fSimCameraMinDistance, m_fCameraDistance );
	return BaseClass::OnUpdate( a_fDeltaTime );
}

void ASimState_PSP::OnRender( TFLOAT a_fDeltaTime )
{
	TRenderInterface_PSP& rRenderer = AGetRenderInterface_PSP();
	AGameRuntimeReport_PSP& rReport = AGetGameRuntimeReport_PSP();
	const TRenderCamera_PSP oCamera = GetRenderCamera();
	rReport.uiSimApples = m_ApplePie.GetApples();
	rReport.uiSimFlour = m_ApplePie.GetFlour();
	rReport.uiSimApplePies = m_ApplePie.GetPies();
	rReport.uiSimSackCoins = m_ApplePie.GetCoins();
	rReport.bSimKitchen = m_ApplePie.IsCooking();
	rReport.bSimSunglasses = m_bHasSunglasses;
	rReport.bSimSquirtEnabled = m_MilkSquirt.IsLoaded();
	rReport.uiSimMilkShots = m_MilkSquirt.GetShots();
	rReport.uiSimMilkDraws = 0;
	rReport.uiSimSquirtedAnimals = m_OtisPestSquirt.GetCount();
	rReport.uiSimSquirtRequired = m_OtisPestSquirt.GetRequired();
	rReport.uiSimFarmAnimalDraws = 0;
	if ( m_ApplePie.IsCooking() )
	{
		m_ApplePie.Render( rRenderer, oCamera );
		rReport.uiSimFrames++;
		return;
	}
	ARenderSimWorld_PSP( oCamera, a_fDeltaTime );
	rReport.uiSimFarmDraws = m_WindmillHelper.Render( rRenderer, oCamera );
	rReport.uiSimRecipeRockDraws = m_RecipeRocks.Render( rRenderer, oCamera );
	m_ApplePie.Render( rRenderer, oCamera );
	rReport.uiSimMilkDraws = m_MilkSquirt.Render( rRenderer, oCamera );
	rReport.uiSimFarmAnimalDraws = m_OtisPestSquirt.Render( rRenderer, oCamera, m_Shadows );
	rReport.uiSimShadowDraws = m_Shadows.Render( m_PlayerShadow, rRenderer, oCamera );
	if ( m_Miles.IsNearby() && m_Shadows.Render( m_MilesShadow, rRenderer, oCamera ) )
		rReport.uiSimShadowDraws++;
	for ( TUINT i = 0; i < m_uiNumQuestAnimals; i++ )
		if ( m_aQuestAnimals[ i ].IsNearby() && m_Shadows.Render( m_aQuestShadows[ i ], rRenderer, oCamera ) )
			rReport.uiSimShadowDraws++;
	rReport.uiSimPlayerLightMaps = rReport.uiSimMilesLightMaps = 0;
	rReport.uiSimPlayerDraws = m_Player.Render( rRenderer, oCamera, rReport.uiSimPlayerLightMaps );
	rReport.uiSimMilesDraws = m_Miles.Render( rRenderer, oCamera, rReport.uiSimMilesLightMaps );
	rReport.uiSimMarkerDraws = !m_SpeechSequence.IsActive() && m_Miles.RenderMarker( rRenderer, oCamera );
	rReport.uiSimQuestAnimalDraws = 0;
	for ( TUINT i = 0; i < m_uiNumQuestAnimals; i++ )
	{
		TUINT uiLightMaps = 0;
		rReport.uiSimQuestAnimalDraws += m_aQuestAnimals[ i ].Render( rRenderer, oCamera, uiLightMaps );
		if ( !m_SpeechSequence.IsActive() && ( ( m_uiQuestAssignedMask & BITFLAG( i ) ) == 0 ||
		     ( IsOtisQuestActive() && m_OtisPestSquirt.GetReply() == m_OtisPestSquirt.GetSuccessReply() ) ) )
			rReport.uiSimMarkerDraws += m_aQuestAnimals[ i ].RenderMarker( rRenderer, oCamera );
	}
	if ( rReport.bSimFogActive )
		rRenderer.ClearFog();
	m_QuestItemCounter.Render( rRenderer );
	m_RecipeRocks.RenderPage( rRenderer );
	rReport.uiSimFrames++;
}

TBOOL ASimState_PSP::ProcessCommand( AInputCommand a_eCommand, const TInputInterface::InputEvent* a_pEvent, TBOOL& a_rStopEvents )
{
	const TBOOL bPressed = a_pEvent->GetEventType() == TInputInterface::EVENT_TYPE_GONE_DOWN;
	if ( m_ApplePie.IsCooking() )
	{
		if ( a_eCommand == AInputCommand_Move )
		{
			const TFLOAT fX = a_pEvent->GetMagnitudeFloat( 0 );
			if ( !m_bKitchenStickHeld && TMath::Abs( fX ) > 0.55f )
				m_ApplePie.ProcessCookingCommand( fX < 0.0f ? AInputCommand_Left : AInputCommand_Right );
			m_bKitchenStickHeld = TMath::Abs( fX ) > 0.4f;
		}
		else if ( bPressed )
			m_ApplePie.ProcessCookingCommand( a_eCommand );
		a_rStopEvents = TTRUE;
		return TTRUE;
	}
	if ( m_RecipeRocks.IsPageOpen() )
	{
		if ( bPressed && ( a_eCommand == AInputCommand_OK || a_eCommand == AInputCommand_Shoot || a_eCommand == AInputCommand_Cancel ) )
			m_RecipeRocks.ClosePage();
		a_rStopEvents = TTRUE;
		return TTRUE;
	}
	if ( ( a_eCommand == AInputCommand_Interact || ( m_SpeechSequence.IsActive() && a_eCommand == AInputCommand_OK ) ) && bPressed )
	{
		if ( m_Player.HasAction() )
		{
			a_rStopEvents = TTRUE;
			return TTRUE;
		}
		const TBOOL bWasStaged = m_SpeechSequence.UsesStaging();
		TBOOL bHandled;
		if ( m_SpeechSequence.IsActive() )
			bHandled = m_SpeechSequence.Interact( TFALSE );
		else if ( m_uiStoryTier == 1 )
		{
			const TBOOL bInRange = m_Miles.IsLoaded() && TVector4::DistanceSq( m_Player.GetPosition(), m_Miles.GetPosition() ) <
			                       s_fQuestInteractionRange_PSP * s_fQuestInteractionRange_PSP;
			bHandled = m_SpeechSequence.Interact( bInRange );
			if ( bHandled )
				m_pSpeakingAnimal = &m_Miles;
		}
		else
			bHandled = StartQuestOffer();
		if ( !bHandled && !m_SpeechSequence.IsActive() && a_eCommand == AInputCommand_Interact )
			bHandled = m_RecipeRocks.Collect( m_Player.GetPosition() );
		if ( !bHandled && !m_SpeechSequence.IsActive() && a_eCommand == AInputCommand_Interact )
		{
			bHandled = m_ApplePie.Interact( m_Player, m_TerrainCollision, m_ApplePie.GetElement() >= AApplePieQuest_PSP::FLOUR );
			if ( m_ApplePie.IsCooking() )
			{
				m_bKitchenStickHeld = TFALSE;
				m_QuestItemCounter.SetCount( AItemCountHudElement_PSP::NONE );
			}
		}
		if ( bHandled )
		{
			m_vStick = TVector2::VEC_ZERO;
			m_Player.StopMovement();
			UpdateSpeechStaging( bWasStaged );
			UpdateQuestOffer();
			a_rStopEvents = TTRUE;
			return TTRUE;
		}
	}
	if ( m_SpeechSequence.IsActive() )
	{
		a_rStopEvents = TTRUE;
		return TTRUE;
	}
	if ( a_eCommand == AInputCommand_Shoot && bPressed && m_MilkSquirt.IsLoaded() && !m_Player.HasAction() )
	{
		m_MilkSquirt.Fire();
		a_rStopEvents = TTRUE;
		return TTRUE;
	}
	if ( a_eCommand == AInputCommand_Move )
	{
		m_vStick.x += a_pEvent->GetMagnitudeFloat( 0 );
		m_vStick.y -= a_pEvent->GetMagnitudeFloat( 1 );
		a_rStopEvents = TTRUE;
		return TTRUE;
	}
	if ( a_eCommand != AInputCommand_Start && a_eCommand != AInputCommand_Quit && a_eCommand != AInputCommand_Cancel )
		return BaseClass::ProcessCommand( a_eCommand, a_pEvent, a_rStopEvents );
	if ( !bPressed )
		return TTRUE;

	a_rStopEvents = TTRUE;
	m_vStick = TVector2::VEC_ZERO;
	AGameStateController::GetSingleton()->StartMenuIfPossible();
	return TTRUE;
}

void ASimState_PSP::ReturnToFrontend()
{
	AGameState* pMenu = AGameStateController::GetSingleton()->FindGameStateOnStack( TPString8( "AFrontEndMainMenuState2" ) );
	Remove();
	ALoadFrontEndWorld_PSP();
	if ( pMenu != TNULL )
		TSTATICCAST( AFrontEndMainMenuState2, pMenu )->PauseBackgroundMusic_PSP( TFALSE );
	ASetGameRuntimePhase_PSP( "frontend-new-game-return" );
}
