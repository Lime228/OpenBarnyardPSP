#include "pch.h"
#include "AMilesWelcome_PSP.h"
#include "AVOStream_PSP.h"
#include "GameInterface/AFrontEndNewGameSelectState.h"
#include "Locale/ALocale.h"
#include "Locale/ALocaleManager.h"

#include <File/TFile.h>
#include <GUI/T2GUIFontManager.h>
#include <Math/TMathInline.h>
#include <Toshi/TStringManager.h>

TOSHI_NAMESPACE_USING

static constexpr TCHAR s_szMilesWelcomeRoot_PSP[] = "local:Data/Interactions/MilesWelcome";

const TCHAR* AMilesWelcome_PSP::GetDataPath()
{
	return "local:Data/Interactions/MilesWelcome/dialogue.psmw";
}

TBOOL AMilesWelcome_PSP::Load()
{
	Close();
	m_uiLines = 0;
	m_bReadDialogue = TFALSE;
	m_bHasStaging = TFALSE;
	TFile* pFile = TFile::Create( GetDataPath(), TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TTRUE;

	static_assert( sizeof( Speech ) == 12 );
	static_assert( sizeof( Staging ) == 72 );
	TUINT32 aHeader[ 3 ];
	TBOOL bRead = pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	              aHeader[ 0 ] == 0x574d5350 && ( aHeader[ 1 ] == 1 || aHeader[ 1 ] == 2 ) &&
	              aHeader[ 2 ] > 0 && aHeader[ 2 ] <= MAX_LINES;
	if ( bRead )
	{
		const TSIZE uiBytes = aHeader[ 2 ] * sizeof( Speech );
		const TSIZE uiStagingBytes = aHeader[ 1 ] == 2 ? sizeof( Staging ) : 0;
		bRead = pFile->GetSize() == sizeof( aHeader ) + uiBytes + uiStagingBytes &&
		        pFile->Read( m_aSpeech, uiBytes ) == uiBytes &&
		        ( uiStagingBytes == 0 || pFile->Read( &m_Staging, uiStagingBytes ) == uiStagingBytes );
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
	if ( aHeader[ 1 ] == 2 )
	{
		const TVector3 vBetweenActors = m_Staging.vMiles - m_Staging.vPlayer;
		const TFLOAT fSpacing = vBetweenActors.x * vBetweenActors.x + vBetweenActors.z * vBetweenActors.z;
		if ( !TMath::IsFinite( m_Staging.vPlayer.MagnitudeSq() ) || !TMath::IsFinite( m_Staging.vMiles.MagnitudeSq() ) ||
		     !( fSpacing > 0.0001f ) )
			return TFALSE;

		for ( const Camera& rCamera : m_Staging.aCameras )
		{
			const TVector3 vDirection = rCamera.vTarget - rCamera.vPosition;
			if ( !TMath::IsFinite( rCamera.vPosition.MagnitudeSq() ) || !TMath::IsFinite( rCamera.vTarget.MagnitudeSq() ) ||
			     !( vDirection.x * vDirection.x + vDirection.z * vDirection.z > 0.0001f ) )
				return TFALSE;
		}
		m_bHasStaging = TTRUE;
	}
	m_uiLines = aHeader[ 2 ];
	return TTRUE;
}

TBOOL AMilesWelcome_PSP::Interact( TBOOL a_bInRange )
{
	if ( IsActive() )
	{
		if ( TUINT( m_iLine + 1 ) == m_uiLines )
		{
			Close();
			m_bReadDialogue = TTRUE;
		}
		else
		{
			AStopSSeqVO_PSP();
			m_iLine++;
			ShowLine();
		}
		return TTRUE;
	}
	if ( !a_bInRange || m_uiLines == 0 || m_bReadDialogue )
		return TFALSE;

	T2GUIFont* pFont = T2GUIFontManager::FindFont( "Rekord18" );
	if ( pFont == TNULL )
		return TFALSE;
	m_Dialog.Create( "Rekord18", pFont );
	m_Dialog.Show();
	m_iLine = 0;
	ShowLine();
	return TTRUE;
}

void AMilesWelcome_PSP::ShowLine()
{
	const Speech& rSpeech = m_aSpeech[ m_iLine ];
	const TWCHAR* wszPlayerName = AFrontEndNewGameSelectState::GetPlayerSelection_PSP().wszName;
	const TWCHAR* wszName = rSpeech.uiSpeaker != 0 ? wszPlayerName : L"Miles";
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
		TStringManager::String8Format( szPath, TARRAYSIZE( szPath ), "%s/%d.padp", s_szMilesWelcomeRoot_PSP, rSpeech.iVoice );
		APlayVoiceStream_PSP( szPath );
	}
}

void AMilesWelcome_PSP::Close()
{
	if ( !IsActive() )
		return;
	AStopSSeqVO_PSP();
	m_iLine = -1;
	m_Dialog.Hide();
}

void AMilesWelcome_PSP::Update( TFLOAT a_fDeltaTime )
{
	if ( IsActive() )
		m_Dialog.Update( a_fDeltaTime );
}
