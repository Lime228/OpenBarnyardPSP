#pragma once

#include "GUI/ASpeechDialog.h"

#include <Math/TVector3.h>

class ASpeechSeqActivity_PSP
{
public:
	static constexpr TUINT MAX_TIER_ANIMALS = 3;

	struct Completion
	{
		TUINT32 uiLoadingPictureMask;
		TUINT32 uiNextTier;
		TUINT32 uiNumAnimals;
		TCHAR aszAnimals[ MAX_TIER_ANIMALS ][ 16 ];
	};

	struct Camera
	{
		Toshi::TVector3 vPosition;
		Toshi::TVector3 vTarget;
	};

	struct Staging
	{
		Toshi::TVector3 vPlayer;
		Toshi::TVector3 vNPC;
		Camera aCameras[ 2 ]; // Player first, as in ASpeechSeqActivity::SetupActors.
	};

	enum QuestPoint : TUINT32
	{
		QUEST_POINT_NONE,
		QUEST_POINT_ENTER_OUT,
		QUEST_POINT_ENTER_IN,
		QUEST_POINT_SPEECH,
		QUEST_POINT_EXIT_OUT,
		QUEST_POINT_EXIT_IN,
		QUEST_POINT_COMPLETE,
	};

	struct Offer
	{
		TUINT32 uiQuestIndex;
		TUINT32 uiSpeakerMessage;
		TUINT32 uiAssignPoint;
		TUINT32 uiCompletePoint;
	};

	struct OfferEffects
	{
		TUINT32 uiSunglassesPoint;
		TUINT32 uiEnableSquirtPoint;
	};

	TBOOL Load( const TCHAR* a_szRoot, TUINT a_uiSpeakerMessage = 138 ); // Miles in older conversation packs.
	TBOOL IsLoaded() const { return m_uiLines != 0; }
	TBOOL Interact( TBOOL a_bInRange );
	void Close();
	void Update( TFLOAT a_fDeltaTime );
	TBOOL IsActive() const { return m_ePhase != WAITING && m_ePhase != COMPLETED; }
	TBOOL IsFading() const { return m_ePhase < NUM_FADES; }
	TBOOL UsesStaging() const { return m_bHasStaging && ( m_ePhase == FADE_ENTER_IN || m_ePhase == SPEAKING || m_ePhase == FADE_EXIT_OUT ); }
	TFLOAT GetFadeAlpha() const;
	TUINT GetLine() const { return m_ePhase == SPEAKING ? m_uiLine + 1 : 0; }
	const Staging* GetStaging() const { return m_bHasStaging ? &m_Staging : TNULL; }
	const Camera& GetActiveCamera() const { return m_Staging.aCameras[ m_aSpeech[ m_uiLine ].uiSpeaker == 0 ? 1 : 0 ]; }
	const Completion* GetCompletion() const { return m_bHasCompletion ? &m_Completion : TNULL; }
	const Offer* GetOffer() const { return m_bHasOffer ? &m_Offer : TNULL; }
	const OfferEffects& GetOfferEffects() const { return m_OfferEffects; }
	QuestPoint GetQuestPoint() const;
	TBOOL HasReachedCompletion() const { return m_ePhase == FADE_EXIT_IN || m_ePhase == COMPLETED; }

private:
	enum Phase
	{
		FADE_ENTER_OUT,
		FADE_ENTER_IN,
		FADE_EXIT_OUT,
		FADE_EXIT_IN,
		NUM_FADES,
		WAITING = NUM_FADES,
		SPEAKING,
		COMPLETED
	};

	struct Speech
	{
		TUINT32 uiMessage;
		TINT32 iVoice;
		TUINT32 uiSpeaker;
	};

	void StartSpeech();
	void ShowLine();
	void HideSpeech();

	static constexpr TUINT MAX_LINES = 32;
	Speech m_aSpeech[ MAX_LINES ];
	ASpeechDialog m_Dialog;
	Staging m_Staging;
	Completion m_Completion;
	Offer m_Offer;
	OfferEffects m_OfferEffects = {};
	TCHAR m_szRoot[ 72 ];
	TWCHAR m_wszLine[ 512 ];
	TFLOAT m_aFadeSeconds[ NUM_FADES ];
	TFLOAT m_fFadeElapsed = 0.0f;
	TUINT m_uiLines = 0;
	TUINT m_uiSpeakerMessage = 0;
	TUINT m_uiLine = 0;
	Phase m_ePhase = WAITING;
	TBOOL m_bHasStaging = TFALSE;
	TBOOL m_bHasFades = TFALSE;
	TBOOL m_bHasCompletion = TFALSE;
	TBOOL m_bHasOffer = TFALSE;
};
