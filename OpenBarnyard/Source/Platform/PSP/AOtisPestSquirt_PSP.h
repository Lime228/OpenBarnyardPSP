#pragma once

#include "AMilkSquirtProjectileLauncher_PSP.h"
#include "ASimAnimal_PSP.h"
#include "AShadowManager_PSP.h"

class AOtisPestSquirt_PSP
{
public:
	static constexpr TUINT MAX_RESIDENT = 3;
	static const TCHAR* GetDataPath();
	TBOOL Load();
	void Unload();
	TBOOL IsLoaded() const { return m_Data.uiActors != 0; }
	TUINT GetReply() const { return m_uiCount >= m_Data.uiRequired ? m_Data.uiSuccess : m_Data.uiReminder; }
	TUINT GetSuccessReply() const { return m_Data.uiSuccess; }
	TUINT GetSpeakerMessage() const { return m_Data.uiSpeaker; }
	TUINT GetRequired() const { return m_Data.uiRequired; }
	TUINT GetIconWidth() const { return m_Data.uiIconWidth; }
	TUINT GetIconHeight() const { return m_Data.uiIconHeight; }
	TUINT GetCount() const { return m_uiCount; }
	void Begin() { m_uiHits = m_uiCount = 0; }
	void RecordHits( TUINT a_uiHits );
	TUINT GetTargets( AMilkSquirtProjectileLauncher_PSP::Target ( &a_rTargets )[ MAX_RESIDENT ] ) const;
	TBOOL Update( TFLOAT a_fDeltaTime, const Toshi::TVector4& a_rPosition, const ATerrainCollision_PSP& a_rTerrain,
	              const AShadowManager_PSP& a_rShadows );
	TUINT Render( Toshi::TRenderInterface_PSP& a_rRenderer, const Toshi::TRenderCamera_PSP& a_rCamera,
	              const AShadowManager_PSP& a_rShadows ) const;
	const TCHAR* GetFailedPath() const { return m_szFailedPath; }

private:
	static constexpr TUINT MAX_ACTORS = 16;

	struct Data
	{
		TUINT32 uiActors;
		TUINT32 uiRequired;
		TUINT32 uiSpeaker;
		TUINT32 uiReminder;
		TUINT32 uiSuccess;
		TUINT32 uiIconWidth;
		TUINT32 uiIconHeight;
	};

	struct Actor
	{
		TCHAR szName[ 16 ];
		Toshi::TVector3 vPosition;
		TFLOAT fFacingX;
		TFLOAT fFacingZ;
		TFLOAT fRadius;
		TFLOAT fHeight;
		TUINT32 uiSnapToGround;
	};

	struct Resident
	{
		ASimAnimal_PSP oAnimal;
		AShadowManager_PSP::Shadow oShadow;
		TUINT uiActor = MAX_ACTORS;
	};

	Data m_Data = {};
	Actor m_aActors[ MAX_ACTORS ];
	Resident m_aResidents[ MAX_RESIDENT ];
	TUINT m_uiHits = 0;
	TUINT m_uiCount = 0;
	TUINT m_uiRejected = 0;
	TCHAR m_szFailedPath[ 88 ] = {};
};
