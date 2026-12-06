#pragma once

#include <Platform/PSP/T2Texture_PSP.h>
#include <Platform/PSP/TModel_PSP.h>
#include <Platform/PSP/TRenderInterface_PSP.h>

class ASimPlayer_PSP;
class ATerrainCollision_PSP;

class AMilkSquirtProjectileLauncher_PSP
{
public:
	struct Target
	{
		Toshi::TVector4 vPosition;
		TFLOAT fRadius;
		TFLOAT fHeight;
		TUINT uiBit;
	};

	static const TCHAR* GetDataPath();
	TBOOL Load();
	void Unload();
	TBOOL IsLoaded() const { return m_Data.uiModels != 0; }
	TBOOL Fire();
	TUINT Update( TFLOAT a_fDeltaTime, const ASimPlayer_PSP& a_rPlayer, const ATerrainCollision_PSP& a_rTerrain,
	              const Target* a_pTargets, TUINT a_uiTargets );
	TUINT Render( Toshi::TRenderInterface_PSP& a_rRenderer, const Toshi::TRenderCamera_PSP& a_rCamera ) const;
	TUINT GetShots() const { return m_uiShots; }

private:
	static constexpr TUINT MAX_MODELS = 5;
	static constexpr TUINT MAX_PARTICLES = 48;

	struct Data
	{
		TUINT32 uiModels;
		TFLOAT fSpeedVariation;
		TFLOAT fSideVariation;
		TFLOAT fUpVariation;
		TFLOAT fSpawnRate;
		TFLOAT fRechargeRate;
		TFLOAT fFireDelay;
		TFLOAT fMaxAmmo;
		TFLOAT fFireSpeed;
		TFLOAT fVerticalAngle;
	};

	struct Particle
	{
		Toshi::TVector3 vPosition;
		Toshi::TVector3 vVelocity;
		TFLOAT fLife;
		TUINT32 uiModel;
	};

	void Spawn( const Toshi::TVector3& a_rPosition, const Toshi::TVector3& a_rVelocity );
	void Emit( const ASimPlayer_PSP& a_rPlayer );
	TUINT UpdateProjectiles( TFLOAT a_fDeltaTime, const ASimPlayer_PSP& a_rPlayer, const ATerrainCollision_PSP& a_rTerrain,
	                         const Target* a_pTargets, TUINT a_uiTargets );

	Data m_Data = {};
	Particle m_aParticles[ MAX_PARTICLES ] = {};
	Particle m_aProjectiles[ 10 ] = {};
	Toshi::TModel_PSP m_aModels[ MAX_MODELS ];
	Toshi::T2Texture m_Texture;
	TFLOAT m_fAmmo = 0.0f;
	TFLOAT m_fFireDelay = 0.0f;
	TFLOAT m_fSquirtTimeLeft = 0.0f;
	TFLOAT m_fSpawnAccumulator = 0.0f;
	TUINT m_uiShots = 0;
	TBOOL m_bLaunchPending = TFALSE;
};
