#pragma once

#include "GUI/ASpeechDialog.h"

class AMilesWelcome_PSP
{
public:
	static const TCHAR* GetDataPath();
	TBOOL Load();
	TBOOL Interact( TBOOL a_bInRange );
	void Close();
	void Update( TFLOAT a_fDeltaTime );
	TBOOL IsActive() const { return m_iLine >= 0; }
	TUINT GetLine() const { return TUINT( m_iLine + 1 ); }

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
	TWCHAR m_wszLine[ 512 ];
	TUINT m_uiLines = 0;
	TINT m_iLine = -1;
	TBOOL m_bReadDialogue = TFALSE;
};
