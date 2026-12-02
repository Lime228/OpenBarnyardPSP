#pragma once

#include "GUI/ASpeechDialog.h"

#include <Math/TVector3.h>

class AMilesWelcome_PSP
{
public:
	struct Camera
	{
		Toshi::TVector3 vPosition;
		Toshi::TVector3 vTarget;
	};

	struct Staging
	{
		Toshi::TVector3 vPlayer;
		Toshi::TVector3 vMiles;
		Camera aCameras[ 2 ]; // Player first, as in ASpeechSeqActivity::SetupActors.
	};

	static const TCHAR* GetDataPath();
	TBOOL Load();
	TBOOL Interact( TBOOL a_bInRange );
	void Close();
	void Update( TFLOAT a_fDeltaTime );
	TBOOL IsActive() const { return m_iLine >= 0; }
	TUINT GetLine() const { return TUINT( m_iLine + 1 ); }
	const Staging* GetStaging() const { return m_bHasStaging ? &m_Staging : TNULL; }
	const Camera& GetActiveCamera() const { return m_Staging.aCameras[ m_aSpeech[ m_iLine ].uiSpeaker == 0 ? 1 : 0 ]; }

private:
	struct Speech
	{
		TUINT32 uiMessage;
		TINT32 iVoice;
		TUINT32 uiSpeaker;
	};

	void ShowLine();

	static constexpr TUINT MAX_LINES = 16;
	Speech m_aSpeech[ MAX_LINES ];
	ASpeechDialog m_Dialog;
	Staging m_Staging;
	TWCHAR m_wszLine[ 512 ];
	TUINT m_uiLines = 0;
	TINT m_iLine = -1;
	TBOOL m_bReadDialogue = TFALSE;
	TBOOL m_bHasStaging = TFALSE;
};
