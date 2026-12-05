#include "pch.h"
#include "ASpeechSeqActivity_PSP.h"
#include "AVOStream_PSP.h"
#include "GameInterface/AFrontEndNewGameSelectState.h"
#include "Locale/ALocale.h"
#include "Locale/ALocaleManager.h"

#include <File/TFile.h>
#include <GUI/T2GUIFontManager.h>
#include <Math/TMathInline.h>
#include <Toshi/TStringManager.h>

TOSHI_NAMESPACE_USING

static TBOOL AValidateMilesCompletion_PSP( const ASpeechSeqActivity_PSP::Completion& a_rCompletion )
{
	static constexpr TUINT32 uiValidLoadingPictureMask = ( 1U << 13 ) - 1;
	if ( a_rCompletion.uiNextTier != 2 || a_rCompletion.uiNumAnimals == 0 ||
	     a_rCompletion.uiNumAnimals > TARRAYSIZE( a_rCompletion.aszAnimals ) ||
	     a_rCompletion.uiLoadingPictureMask == 0 || ( a_rCompletion.uiLoadingPictureMask & ~uiValidLoadingPictureMask ) != 0 )
		return TFALSE;

	for ( TUINT i = 0; i < a_rCompletion.uiNumAnimals; i++ )
	{
		const auto& rName = a_rCompletion.aszAnimals[ i ];
		TSIZE uiLength = 0;
		for ( ; uiLength < TARRAYSIZE( rName ) && rName[ uiLength ] != '\0'; uiLength++ )
		{
			const TCHAR c = rName[ uiLength ];
			if ( !( c >= 'a' && c <= 'z' ) && !( c >= '0' && c <= '9' ) && c != '_' )
				return TFALSE;
		}
		if ( uiLength == 0 || uiLength == TARRAYSIZE( rName ) )
			return TFALSE;
		for ( TUINT k = 0; k < i; k++ )
			if ( TStringManager::String8Compare( rName, a_rCompletion.aszAnimals[ k ] ) == 0 )
				return TFALSE;
	}
	return TTRUE;
}

TBOOL ASpeechSeqActivity_PSP::Load( const TCHAR* a_szRoot, TUINT a_uiSpeakerMessage )
{
	Close();
	m_uiLines = 0;
	m_bHasStaging = TFALSE;
	m_bHasFades = TFALSE;
	m_bHasCompletion = TFALSE;
	m_bHasOffer = TFALSE;
	m_OfferEffects = {};
	TStringManager::String8Copy( m_szRoot, a_szRoot, TARRAYSIZE( m_szRoot ) );
	TCHAR szPath[ 88 ];
	TStringManager::String8Format( szPath, TARRAYSIZE( szPath ), "%s/dialogue.psmw", m_szRoot );
	TFile* pFile = TFile::Create( szPath, TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TTRUE;

	static_assert( sizeof( Speech ) == 12 );
	static_assert( sizeof( Staging ) == 72 );
	static_assert( sizeof( Completion ) == 60 );
	static_assert( sizeof( Offer ) == 16 );
	static_assert( sizeof( OfferEffects ) == 8 );
	TUINT32 aHeader[ 3 ];
	TBOOL bRead = pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	              aHeader[ 0 ] == 0x574d5350 && aHeader[ 1 ] >= 1 && aHeader[ 1 ] <= 6 &&
	              aHeader[ 2 ] > 0 && aHeader[ 2 ] <= MAX_LINES;
	if ( bRead )
	{
		const TSIZE uiBytes = aHeader[ 2 ] * sizeof( Speech );
		const TSIZE uiStagingBytes = aHeader[ 1 ] >= 2 ? sizeof( Staging ) : 0;
		const TSIZE uiFadeBytes = aHeader[ 1 ] >= 3 ? sizeof( m_aFadeSeconds ) : 0;
		const TSIZE uiCompletionBytes = aHeader[ 1 ] == 4 ? sizeof( Completion ) : 0;
		const TSIZE uiOfferBytes = aHeader[ 1 ] >= 5 ? sizeof( Offer ) : 0;
		const TSIZE uiEffectsBytes = aHeader[ 1 ] == 6 ? sizeof( OfferEffects ) : 0;
		bRead = pFile->GetSize() == sizeof( aHeader ) + uiBytes + uiStagingBytes + uiFadeBytes + uiCompletionBytes + uiOfferBytes + uiEffectsBytes &&
		        pFile->Read( m_aSpeech, uiBytes ) == uiBytes &&
		        ( uiStagingBytes == 0 || pFile->Read( &m_Staging, uiStagingBytes ) == uiStagingBytes ) &&
		        ( uiFadeBytes == 0 || pFile->Read( m_aFadeSeconds, uiFadeBytes ) == uiFadeBytes ) &&
		        ( uiCompletionBytes == 0 || pFile->Read( &m_Completion, uiCompletionBytes ) == uiCompletionBytes ) &&
		        ( uiOfferBytes == 0 || pFile->Read( &m_Offer, uiOfferBytes ) == uiOfferBytes ) &&
		        ( uiEffectsBytes == 0 || pFile->Read( &m_OfferEffects, uiEffectsBytes ) == uiEffectsBytes );
	}
	pFile->Destroy();
	if ( !bRead )
		return TFALSE;
	for ( TUINT i = 0; i < aHeader[ 2 ]; i++ )
	{
		const Speech& rSpeech = m_aSpeech[ i ];
		if ( rSpeech.uiMessage == 0 || rSpeech.uiMessage >= TUINT( ALocaleManager::Interface()->GetNumStrings() ) ||
		     rSpeech.iVoice < -1 || rSpeech.uiSpeaker > 1 )
			return TFALSE;
	}
	if ( aHeader[ 1 ] >= 2 )
	{
		const TVector3 vBetweenActors = m_Staging.vNPC - m_Staging.vPlayer;
		const TFLOAT fSpacing = vBetweenActors.x * vBetweenActors.x + vBetweenActors.z * vBetweenActors.z;
		if ( !TMath::IsFinite( m_Staging.vPlayer.MagnitudeSq() ) || !TMath::IsFinite( m_Staging.vNPC.MagnitudeSq() ) ||
		     !( fSpacing > 0.0001f ) )
			return TFALSE;

		for ( const Camera& rCamera : m_Staging.aCameras )
		{
			const TVector3 vDirection = rCamera.vTarget - rCamera.vPosition;
			if ( !TMath::IsFinite( rCamera.vPosition.MagnitudeSq() ) || !TMath::IsFinite( rCamera.vTarget.MagnitudeSq() ) ||
			     !( vDirection.x * vDirection.x + vDirection.z * vDirection.z > 0.0001f ) )
				return TFALSE;
		}
	}
	if ( aHeader[ 1 ] >= 3 )
	{
		for ( TFLOAT fSeconds : m_aFadeSeconds )
			if ( !TMath::IsFinite( fSeconds ) || fSeconds <= 0.0f )
				return TFALSE;
	}
	if ( aHeader[ 1 ] == 4 && !AValidateMilesCompletion_PSP( m_Completion ) )
		return TFALSE;
	if ( aHeader[ 1 ] >= 5 && ( m_Offer.uiSpeakerMessage == 0 ||
	     m_Offer.uiSpeakerMessage >= TUINT( ALocaleManager::Interface()->GetNumStrings() ) ||
	     m_Offer.uiAssignPoint == QUEST_POINT_NONE || m_Offer.uiAssignPoint > QUEST_POINT_COMPLETE ||
	     m_Offer.uiCompletePoint > QUEST_POINT_COMPLETE ||
	     ( m_Offer.uiCompletePoint != QUEST_POINT_NONE && m_Offer.uiCompletePoint < m_Offer.uiAssignPoint ) ) )
		return TFALSE;
	if ( m_OfferEffects.uiSunglassesPoint > QUEST_POINT_COMPLETE || m_OfferEffects.uiEnableSquirtPoint > QUEST_POINT_COMPLETE )
		return TFALSE;
	m_bHasStaging = aHeader[ 1 ] >= 2;
	m_bHasFades = aHeader[ 1 ] >= 3;
	m_bHasCompletion = aHeader[ 1 ] == 4;
	m_bHasOffer = aHeader[ 1 ] >= 5;
	m_uiSpeakerMessage = m_bHasOffer ? m_Offer.uiSpeakerMessage : a_uiSpeakerMessage;
	if ( m_uiSpeakerMessage == 0 || m_uiSpeakerMessage >= TUINT( ALocaleManager::Interface()->GetNumStrings() ) )
		return TFALSE;
	m_uiLines = aHeader[ 2 ];
	return TTRUE;
}

TBOOL ASpeechSeqActivity_PSP::Interact( TBOOL a_bInRange )
{
	if ( m_ePhase == SPEAKING )
	{
		if ( m_uiLine + 1 == m_uiLines )
		{
			HideSpeech();
			m_ePhase = m_bHasFades ? FADE_EXIT_OUT : COMPLETED;
		}
		else
		{
			AStopSSeqVO_PSP();
			m_uiLine++;
			ShowLine();
		}
		return TTRUE;
	}
	if ( m_ePhase != WAITING || !a_bInRange || m_uiLines == 0 )
		return TFALSE;

	T2GUIFont* pFont = T2GUIFontManager::FindFont( "Rekord18" );
	if ( pFont == TNULL )
		return TFALSE;
	m_Dialog.Create( "Rekord18", pFont );
	if ( m_bHasFades )
		m_ePhase = FADE_ENTER_OUT;
	else
		StartSpeech();
	return TTRUE;
}

void ASpeechSeqActivity_PSP::StartSpeech()
{
	m_ePhase = SPEAKING;
	m_Dialog.Show();
	ShowLine();
}

void ASpeechSeqActivity_PSP::ShowLine()
{
	const Speech& rSpeech = m_aSpeech[ m_uiLine ];
	const TWCHAR* wszPlayerName = AFrontEndNewGameSelectState::GetPlayerSelection_PSP().wszName;
	const TWCHAR* wszNPC = ALocaleManager::Interface()->GetString( m_uiSpeakerMessage );
	const TWCHAR* wszName = rSpeech.uiSpeaker != 0 ? wszPlayerName : wszNPC;
	TWCHAR wszFormatted[ TARRAYSIZE( m_wszLine ) ];
	ALocale::FormatInputTags( wszFormatted, TARRAYSIZE( wszFormatted ), rSpeech.uiMessage );

	// ASpeechActivity substitutes the active profile in the retail player-name tag.
	static constexpr TWCHAR s_wszPlayerTag[] = L"%player_name";
	static constexpr TSIZE s_uiTagLength = TARRAYSIZE( s_wszPlayerTag ) - 1;
	TSIZE uiLength = 0;
	const TWCHAR* pSource = wszFormatted;
	while ( *pSource != L'\0' && uiLength + 1 < TARRAYSIZE( m_wszLine ) )
	{
		if ( TStringManager::String16Compare( pSource, s_wszPlayerTag, s_uiTagLength ) == 0 )
		{
			for ( const TWCHAR* pName = wszPlayerName; *pName != L'\0' && uiLength + 1 < TARRAYSIZE( m_wszLine ); pName++ )
				m_wszLine[ uiLength++ ] = *pName;
			pSource += s_uiTagLength;
		}
		else
			m_wszLine[ uiLength++ ] = *pSource++;
	}
	m_wszLine[ uiLength ] = L'\0';

	m_Dialog.Reset();
	m_Dialog.SetName( wszName, 0xff8de57c );
	m_Dialog.SetText( m_wszLine, 0xffffffff );
	m_Dialog.ShowPrompt();
	if ( rSpeech.iVoice >= 0 )
	{
		TCHAR szPath[ 88 ];
		TStringManager::String8Format( szPath, TARRAYSIZE( szPath ), "%s/%d.padp", m_szRoot, rSpeech.iVoice );
		APlayVoiceStream_PSP( szPath );
	}
}

void ASpeechSeqActivity_PSP::HideSpeech()
{
	AStopSSeqVO_PSP();
	m_Dialog.Hide();
}

void ASpeechSeqActivity_PSP::Close()
{
	if ( m_ePhase == SPEAKING )
		HideSpeech();
	m_ePhase = WAITING;
	m_uiLine = 0;
	m_fFadeElapsed = 0.0f;
}

TFLOAT ASpeechSeqActivity_PSP::GetFadeAlpha() const
{
	if ( !IsFading() )
		return 0.0f;
	const TFLOAT fProgress = m_fFadeElapsed / m_aFadeSeconds[ m_ePhase ];
	return m_ePhase == FADE_ENTER_OUT || m_ePhase == FADE_EXIT_OUT ? fProgress : 1.0f - fProgress;
}

ASpeechSeqActivity_PSP::QuestPoint ASpeechSeqActivity_PSP::GetQuestPoint() const
{
	switch ( m_ePhase )
	{
		case FADE_ENTER_OUT: return QUEST_POINT_ENTER_OUT;
		case FADE_ENTER_IN: return QUEST_POINT_ENTER_IN;
		case SPEAKING: return QUEST_POINT_SPEECH;
		case FADE_EXIT_OUT: return QUEST_POINT_EXIT_OUT;
		case FADE_EXIT_IN: return QUEST_POINT_EXIT_IN;
		case COMPLETED: return QUEST_POINT_COMPLETE;
		default: return QUEST_POINT_NONE;
	}
}

void ASpeechSeqActivity_PSP::Update( TFLOAT a_fDeltaTime )
{
	if ( m_ePhase == SPEAKING )
		m_Dialog.Update( a_fDeltaTime );
	if ( !IsFading() )
		return;

	const TFLOAT fDuration = m_aFadeSeconds[ m_ePhase ];
	if ( m_fFadeElapsed < fDuration )
	{
		m_fFadeElapsed = TMath::Min( fDuration, m_fFadeElapsed + a_fDeltaTime );
		return;
	}

	m_fFadeElapsed = 0.0f;
	switch ( m_ePhase )
	{
		case FADE_ENTER_OUT: m_ePhase = FADE_ENTER_IN; break;
		case FADE_ENTER_IN: StartSpeech(); break;
		case FADE_EXIT_OUT: m_ePhase = FADE_EXIT_IN; break;
		case FADE_EXIT_IN: m_ePhase = COMPLETED; break;
		default: TASSERT( TFALSE ); break;
	}
}
