#include "pch.h"
#include "AMilkSquirtProjectileLauncher_PSP.h"

#include "ASimPlayer_PSP.h"
#include "ATerrainCollision_PSP.h"

#include <File/TFile.h>
#include <Math/TMathInline.h>
#include <Platform/PSP/TModelFactory_PSP.h>
#include <Platform/PSP/TTextureFactory_PSP.h>
#include <Toshi/TStringManager.h>

#include <cstdlib>

TOSHI_NAMESPACE_USING

static constexpr TCHAR s_szMilkSquirtData_PSP[] = "local:Data/Units/MilkSquirt/launcher.psmq";
static constexpr TFLOAT s_fSquirtSeconds_PSP = 0.3f;

const TCHAR* AMilkSquirtProjectileLauncher_PSP::GetDataPath()
{
	return s_szMilkSquirtData_PSP;
}

TBOOL AMilkSquirtProjectileLauncher_PSP::Load()
{
	Unload();
	TFile* pFile = TFile::Create( GetDataPath(), TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TFALSE;
	static_assert( sizeof( Data ) == 40 );
	TUINT32 aHeader[ 2 ];
	Data oData;
	const TBOOL bRead = pFile->GetSize() == sizeof( aHeader ) + sizeof( oData ) &&
	                    pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	                    aHeader[ 0 ] == 0x514d5350 && aHeader[ 1 ] == 1 &&
	                    pFile->Read( &oData, sizeof( oData ) ) == sizeof( oData );
	pFile->Destroy();
	if ( !bRead || oData.uiModels == 0 || oData.uiModels > MAX_MODELS ||
	     !( oData.fSpeedVariation >= 0.0f && oData.fSpeedVariation < 1.0f &&
	        oData.fSideVariation >= 0.0f && oData.fSideVariation <= 1.0f &&
	        oData.fUpVariation >= 0.0f && oData.fUpVariation <= 1.0f &&
	        oData.fSpawnRate > 0.0f && oData.fSpawnRate <= 200.0f &&
	        oData.fRechargeRate >= 0.0f && oData.fRechargeRate <= 20.0f &&
	        oData.fFireDelay >= s_fSquirtSeconds_PSP && oData.fFireDelay <= 10.0f &&
	        oData.fMaxAmmo >= 1.0f && oData.fMaxAmmo <= 100.0f &&
	        oData.fFireSpeed > 0.0f && oData.fFireSpeed <= 100.0f &&
	        oData.fVerticalAngle > -TMath::HALF_PI && oData.fVerticalAngle < TMath::HALF_PI ) )
		return TFALSE;

	const TModelFactory_PSP oModelFactory;
	const TTextureFactory_PSP oTextureFactory;
	if ( !oTextureFactory.CreateTextureFromFile( m_Texture, "local:Data/Units/MilkSquirt/drops.ptex" ) )
		return TFALSE;
	for ( TUINT i = 0; i < oData.uiModels; i++ )
	{
		TCHAR szPath[ 48 ];
		TStringManager::String8Format( szPath, TARRAYSIZE( szPath ), "local:Data/Units/MilkSquirt/drop-%u.pmes", i );
		if ( !oModelFactory.CreateModelFromFile( m_aModels[ i ], szPath ) )
		{
			Unload();
			return TFALSE;
		}
	}
	m_Data = oData;
	m_fAmmo = oData.fMaxAmmo;
	return TTRUE;
}

void AMilkSquirtProjectileLauncher_PSP::Unload()
{
	for ( TModel_PSP& rModel : m_aModels )
		rModel.Unload();
	m_Texture.Unload();
	for ( Particle& rParticle : m_aParticles )
		rParticle.fLife = 0.0f;
	m_Data = {};
	m_fAmmo = m_fFireDelay = m_fSquirtTimeLeft = m_fSpawnAccumulator = 0.0f;
	m_uiShots = 0;
}

TBOOL AMilkSquirtProjectileLauncher_PSP::Fire()
{
	if ( !IsLoaded() || m_fFireDelay > 0.0f || m_fAmmo <= 0.5f )
		return TFALSE;
	m_fAmmo = TMath::Max( 0.0f, m_fAmmo - 1.0f );
	m_fFireDelay = m_Data.fFireDelay;
	m_fSquirtTimeLeft = s_fSquirtSeconds_PSP;
	m_fSpawnAccumulator = 1.0f;
	m_uiShots++;
	return TTRUE;
}

void AMilkSquirtProjectileLauncher_PSP::Spawn( const TVector3& a_rPosition, const TVector3& a_rVelocity )
{
	for ( Particle& rParticle : m_aParticles )
	{
		if ( rParticle.fLife > 0.0f )
			continue;
		rParticle = { a_rPosition, a_rVelocity, 3.0f, TUINT32( std::rand() ) % m_Data.uiModels };
		return;
	}
}

static TFLOAT ARandomMilkVariation_PSP( TFLOAT a_fRange )
{
	return a_fRange * ( 2.0f * TFLOAT( std::rand() % 1000 ) / 999.0f - 1.0f );
}

void AMilkSquirtProjectileLauncher_PSP::Emit( const ASimPlayer_PSP& a_rPlayer )
{
	TVector4 vUdder;
	if ( !a_rPlayer.GetUdderPosition( vUdder ) )
		return;
	const TVector3& rFacing = a_rPlayer.GetFacing().AsVector3();
	const TVector3 vRight( rFacing.z, 0.0f, -rFacing.x );
	const TFLOAT fHorizontalSpeed = m_Data.fFireSpeed * TMath::Cos( m_Data.fVerticalAngle );
	const TVector3 vAim( rFacing.x * fHorizontalSpeed, -m_Data.fFireSpeed * TMath::Sin( m_Data.fVerticalAngle ), rFacing.z * fHorizontalSpeed );
	static constexpr TFLOAT s_afOffsets[ 4 ][ 3 ] = {
		{ -0.05f, -0.05f, 0.25f },
		{ 0.05f, -0.05f, 0.15f },
		{ -0.05f, 0.05f, 0.05f },
		{ 0.05f, 0.05f, 0.0f },
	};
	for ( const auto& rOffset : s_afOffsets )
	{
		TVector3 vSide;
		vSide.Multiply( vRight, rOffset[ 0 ] );
		TVector3 vForward;
		vForward.Multiply( rFacing, rOffset[ 2 ] );
		TVector3 vPosition = vUdder.AsVector3() + vSide + vForward;
		vPosition.y += rOffset[ 1 ];

		TVector3 vVelocity;
		vVelocity.Multiply( vAim, 1.0f + ARandomMilkVariation_PSP( m_Data.fSpeedVariation ) );
		TVector3 vSideVelocity;
		vSideVelocity.Multiply( vRight, ARandomMilkVariation_PSP( m_Data.fSideVariation ) );
		vVelocity += vSideVelocity;
		vVelocity.y += ARandomMilkVariation_PSP( m_Data.fUpVariation );
		Spawn( vPosition, vVelocity );
	}
}

void AMilkSquirtProjectileLauncher_PSP::Update( TFLOAT a_fDeltaTime, const ASimPlayer_PSP& a_rPlayer, const ATerrainCollision_PSP& a_rTerrain )
{
	if ( !IsLoaded() )
		return;
	m_fAmmo = TMath::Min( m_Data.fMaxAmmo, m_fAmmo + m_Data.fRechargeRate * a_fDeltaTime );
	m_fFireDelay = TMath::Max( 0.0f, m_fFireDelay - a_fDeltaTime );
	for ( Particle& rParticle : m_aParticles )
	{
		if ( rParticle.fLife <= 0.0f )
			continue;
		const TFLOAT fPreviousY = rParticle.vPosition.y;
		TVector3 vStep;
		vStep.Multiply( rParticle.vVelocity, a_fDeltaTime );
		rParticle.vPosition += vStep;
		rParticle.vPosition.y += 4.9f * a_fDeltaTime * a_fDeltaTime;
		rParticle.vVelocity.y += 9.8f * a_fDeltaTime;
		rParticle.fLife -= a_fDeltaTime;
		TFLOAT fDrop = rParticle.vPosition.y - fPreviousY;
		if ( fDrop > 0.0f && a_rTerrain.CollideVertical( rParticle.vPosition.x, rParticle.vPosition.z, fPreviousY, TTRUE, fDrop ) )
			rParticle.fLife = 0.0f;
	}
	if ( m_fSquirtTimeLeft <= 0.0f )
		return;
	// Keep the original four origins and simulate one fifth of the PC particle rate.
	m_fSpawnAccumulator += TMath::Min( a_fDeltaTime, m_fSquirtTimeLeft ) * ( m_Data.fSpawnRate * 0.2f );
	m_fSquirtTimeLeft -= a_fDeltaTime;
	while ( m_fSpawnAccumulator >= 1.0f )
	{
		Emit( a_rPlayer );
		m_fSpawnAccumulator -= 1.0f;
	}
}

TUINT AMilkSquirtProjectileLauncher_PSP::Render( TRenderInterface_PSP& a_rRenderer, const TRenderCamera_PSP& a_rCamera ) const
{
	static const TRenderMaterial_PSP s_Material = {
		TTRUE, TRENDERTEXTUREFUNCTION_PSP_MODULATE, TRENDERCULLMODE_PSP_NONE, TRENDERALPHAMODE_PSP_OPAQUE,
		TRENDERTEXTUREADDRESS_PSP_CLAMP, TRENDERTEXTUREADDRESS_PSP_CLAMP,
	};
	TUINT uiDraws = 0;
	for ( const Particle& rParticle : m_aParticles )
	{
		if ( rParticle.fLife <= 0.0f )
			continue;
		if ( uiDraws == 0 )
			a_rRenderer.BeginWorldModelBatch( a_rCamera );
		TVector4 vDirection( rParticle.vVelocity );
		vDirection.Normalise();
		TMatrix44 oWorld;
		oWorld.Identity();
		oWorld.LookAtDirection( vDirection, TVector4::VEC_NEGY );
		oWorld.SetTranslation( TVector4( rParticle.vPosition ) );
		a_rRenderer.DrawWorldModel( m_aModels[ rParticle.uiModel ], oWorld, s_Material, &m_Texture );
		uiDraws++;
	}
	return uiDraws;
}
