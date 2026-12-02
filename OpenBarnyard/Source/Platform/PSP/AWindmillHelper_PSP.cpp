#include "pch.h"
#include "AWindmillHelper_PSP.h"
#include "ARandom.h"

#include <File/TFile.h>
#include <Math/TMathInline.h>
#include <Platform/PSP/TModelFactory_PSP.h>
#include <Platform/PSP/TTextureFactory_PSP.h>
#include <Toshi/TStringManager.h>

#include <cmath>

TOSHI_NAMESPACE_USING

static constexpr TCHAR s_szFarmObjectsRoot_PSP[] = "local:Data/Terrain/EnvMain/FarmObjects";
static constexpr TFLOAT s_fWindmillFadeStart_PSP = 80.0f;
static constexpr TFLOAT s_fWindmillFadeEnd_PSP = 100.0f;

static TBOOL AReadFarmMatrix_PSP( TFile& a_rFile, TMatrix44& a_rMatrix )
{
	static_assert( sizeof( TMatrix44 ) == 16 * sizeof( TFLOAT ) );
	if ( a_rFile.Read( &a_rMatrix, sizeof( a_rMatrix ) ) != sizeof( a_rMatrix ) )
		return TFALSE;
	for ( TUINT i = 0; i < 4; i++ )
	{
		const TVector4& rBasis = a_rMatrix.AsBasisVector4( i );
		if ( !TMath::IsFinite( rBasis.x ) || !TMath::IsFinite( rBasis.y ) || !TMath::IsFinite( rBasis.z ) ||
		     rBasis.w != ( i == 3 ? 1.0f : 0.0f ) )
			return TFALSE;
	}
	return TTRUE;
}

TBOOL AWindmillHelper_PSP::Load( TBOOL a_bAnimateSign )
{
	Unload();
	TStringManager::String8Format( m_szPath, sizeof( m_szPath ), "%s/farm-objects.pfao", s_szFarmObjectsRoot_PSP );
	TFile* pFile = TFile::Create( m_szPath, TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TTRUE;

	static_assert( sizeof( Family ) == 4 && sizeof( Material ) == 4 );
	TUINT32 aHeader[ 4 ];
	TBOOL bRead = pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	              aHeader[ 0 ] == 0x4f414650 && aHeader[ 1 ] == 1 &&
	              aHeader[ 2 ] > 0 && aHeader[ 2 ] <= MAX_MESHES && aHeader[ 3 ] > 0 && aHeader[ 3 ] <= MAX_TEXTURES;
	if ( bRead )
	{
		const TSIZE uiMaterials = aHeader[ 2 ] * sizeof( Material );
		bRead = pFile->GetSize() == sizeof( aHeader ) + NUM_PLACEMENTS * ( sizeof( TMatrix44 ) + sizeof( TFLOAT ) ) +
		                            2 * sizeof( TMatrix44 ) + sizeof( m_aFamilies ) + uiMaterials;
		for ( TUINT i = 0; bRead && i < NUM_PLACEMENTS; i++ )
		{
			Placement& rPlacement = m_aPlacements[ i ];
			bRead = AReadFarmMatrix_PSP( *pFile, rPlacement.oLocator ) &&
			        pFile->Read( &rPlacement.fScale, sizeof( TFLOAT ) ) == sizeof( TFLOAT ) &&
			        rPlacement.fScale > 0.0f && rPlacement.fScale <= 3.0f;
			rPlacement.fYaw = rPlacement.fTargetYaw = rPlacement.fPhase = 0.0f;
		}
		bRead = bRead && AReadFarmMatrix_PSP( *pFile, m_oBladesAttachment ) && AReadFarmMatrix_PSP( *pFile, m_oPointerAttachment ) &&
		        pFile->Read( m_aFamilies, sizeof( m_aFamilies ) ) == sizeof( m_aFamilies ) &&
		        pFile->Read( m_aMaterials, uiMaterials ) == uiMaterials;
	}
	pFile->Destroy();
	if ( !bRead )
		return TFALSE;

	TUINT uiCoveredMeshes = 0;
	for ( const Family& rFamily : m_aFamilies )
	{
		if ( rFamily.uiFirstMesh != uiCoveredMeshes || rFamily.uiMeshCount == 0 )
			return TFALSE;
		uiCoveredMeshes += rFamily.uiMeshCount;
	}
	if ( uiCoveredMeshes != aHeader[ 2 ] )
		return TFALSE;
	for ( TUINT i = 0; i < aHeader[ 2 ]; i++ )
	{
		const Material& rMaterial = m_aMaterials[ i ];
		if ( rMaterial.uiTexture >= aHeader[ 3 ] || rMaterial.uiAlpha > TRENDERALPHAMODE_PSP_ADDITIVE ||
		     rMaterial.uiAddressU > TRENDERTEXTUREADDRESS_PSP_CLAMP || rMaterial.uiAddressV > TRENDERTEXTUREADDRESS_PSP_CLAMP )
			return TFALSE;
	}

	const TTextureFactory_PSP oTextureFactory;
	for ( TUINT i = 0; i < aHeader[ 3 ]; i++ )
	{
		TStringManager::String8Format( m_szPath, sizeof( m_szPath ), "%s/texture_%u.ptex", s_szFarmObjectsRoot_PSP, i );
		if ( !oTextureFactory.CreateTextureFromFile( m_aTextures[ i ], m_szPath ) )
		{
			Unload();
			return TFALSE;
		}
		m_uiTextureCount++;
	}
	const TModelFactory_PSP oModelFactory;
	for ( TUINT i = 0; i < aHeader[ 2 ]; i++ )
	{
		TStringManager::String8Format( m_szPath, sizeof( m_szPath ), "%s/mesh_%u.pmes", s_szFarmObjectsRoot_PSP, i );
		if ( !oModelFactory.CreateModelFromFile( m_aMeshes[ i ], m_szPath ) )
		{
			Unload();
			return TFALSE;
		}
		m_uiMeshCount++;
		if ( m_aMeshes[ i ].GetFormat() != TMODELFORMAT_PSP_TEXTURE_COLOUR_XYZ )
		{
			Unload();
			return TFALSE;
		}
	}
	m_bAnimateSign = a_bAnimateSign;
	m_szPath[ 0 ] = '\0';
	return TTRUE;
}

void AWindmillHelper_PSP::Unload()
{
	while ( m_uiMeshCount != 0 )
		m_aMeshes[ --m_uiMeshCount ].Unload();
	while ( m_uiTextureCount != 0 )
		m_aTextures[ --m_uiTextureCount ].Unload();
}

static TFLOAT AFarmObjectDepth_PSP( const TMatrix44& a_rWorld, const TRenderCamera_PSP& a_rCamera )
{
	const TVector3 vCamera( a_rCamera.aPosition[ 0 ], a_rCamera.aPosition[ 1 ], a_rCamera.aPosition[ 2 ] );
	const TVector3 vForward( a_rCamera.aDirection[ 0 ], a_rCamera.aDirection[ 1 ], a_rCamera.aDirection[ 2 ] );
	return TVector3::DotProduct( a_rWorld.GetTranslation().AsVector3() - vCamera, vForward );
}

static void AUpdateFarmYaw_PSP( TFLOAT& a_rfYaw, TFLOAT& a_rfTargetYaw, TFLOAT a_fRange, TFLOAT a_fStep )
{
	// EnvMain starts with AWindmillHelper::ms_fWindDirection at zero.
	if ( a_rfTargetYaw == a_rfYaw && ARandom::IsSingletonCreated() )
		a_rfTargetYaw = ARandom::GetSingleton()->m_oRandom.GetFloatMinMax( -a_fRange, a_fRange );
	TFLOAT fDelta = a_rfTargetYaw - a_rfYaw;
	TMath::Clip( fDelta, -a_fStep, a_fStep );
	a_rfYaw += fDelta;
}

void AWindmillHelper_PSP::Update( const TRenderCamera_PSP& a_rCamera, TFLOAT a_fDeltaTime )
{
	if ( m_uiMeshCount == 0 || !TMath::IsFinite( a_fDeltaTime ) || a_fDeltaTime <= 0.0f )
		return;

	for ( TUINT i = 0; i < NUM_PLACEMENTS; i++ )
	{
		Placement& rPlacement = m_aPlacements[ i ];
		const TFLOAT fDepth = AFarmObjectDepth_PSP( rPlacement.oLocator, a_rCamera );
		const TBOOL bWindmill = i <= WINDMILL_02;
		if ( fDepth < -8.0f || fDepth >= ( bWindmill ? s_fWindmillFadeEnd_PSP : 280.0f ) )
			continue;
		if ( bWindmill )
		{
			AUpdateFarmYaw_PSP( rPlacement.fYaw, rPlacement.fTargetYaw, 0.1f, TMath::PI * 0.025f * a_fDeltaTime );
			rPlacement.fPhase += TMath::PI * a_fDeltaTime;
		}
		else if ( i == WEATHERVANE )
			AUpdateFarmYaw_PSP( rPlacement.fYaw, rPlacement.fTargetYaw, 0.05f, TMath::PI * 0.1f * a_fDeltaTime );
		else if ( i == WHEEL )
			rPlacement.fPhase += TMath::PI * 0.25f * a_fDeltaTime;
		else if ( m_bAnimateSign )
			rPlacement.fPhase += 1.5f * a_fDeltaTime;
		if ( rPlacement.fPhase >= TMath::TWO_PI )
			rPlacement.fPhase = fmodf( rPlacement.fPhase, TMath::TWO_PI );
	}
}

TUINT AWindmillHelper_PSP::DrawFamily( TRenderInterface_PSP& a_rRenderer, FamilyId a_eFamily, const TMatrix44& a_rWorld,
                                      TUINT8 a_uiOpacity ) const
{
	const Family& rFamily = m_aFamilies[ a_eFamily ];
	for ( TUINT i = rFamily.uiFirstMesh; i < rFamily.uiFirstMesh + rFamily.uiMeshCount; i++ )
	{
		const Material& rMaterial = m_aMaterials[ i ];
		const TRenderMaterial_PSP oMaterial = {
			TTRUE, TRENDERTEXTUREFUNCTION_PSP_MODULATE, TRENDERCULLMODE_PSP_NONE,
			a_uiOpacity == 255 ? TRenderAlphaMode_PSP( rMaterial.uiAlpha ) : TRENDERALPHAMODE_PSP_BLEND,
			TRenderTextureAddress_PSP( rMaterial.uiAddressU ), TRenderTextureAddress_PSP( rMaterial.uiAddressV ),
		};
		a_rRenderer.DrawWorldModel( m_aMeshes[ i ], a_rWorld, oMaterial, &m_aTextures[ rMaterial.uiTexture ], a_uiOpacity );
	}
	return rFamily.uiMeshCount;
}

TUINT AWindmillHelper_PSP::Render( TRenderInterface_PSP& a_rRenderer, const TRenderCamera_PSP& a_rCamera ) const
{
	if ( m_uiMeshCount == 0 )
		return 0;

	a_rRenderer.BeginWorldModelBatch( a_rCamera );
	TUINT uiDraws = 0;
	for ( TUINT i = 0; i < NUM_PLACEMENTS; i++ )
	{
		const Placement& rPlacement = m_aPlacements[ i ];
		const TFLOAT fDepth = AFarmObjectDepth_PSP( rPlacement.oLocator, a_rCamera );
		const TBOOL bWindmill = i <= WINDMILL_02;
		if ( fDepth < -8.0f || fDepth >= ( bWindmill ? s_fWindmillFadeEnd_PSP : 280.0f ) )
			continue;

		TMatrix44 oWorld = rPlacement.oLocator;
		if ( bWindmill )
		{
			oWorld.RotateZ( rPlacement.fYaw );
			TMatrix44 oBlades;
			oBlades.Multiply( oWorld, m_oBladesAttachment );
			oBlades.RotateY( -rPlacement.fPhase );
			oBlades.Scale( rPlacement.fScale );
			oWorld.Scale( rPlacement.fScale );
			const TFLOAT fOpacity = TMath::Min( 1.0f, ( s_fWindmillFadeEnd_PSP - fDepth ) /
			                                         ( s_fWindmillFadeEnd_PSP - s_fWindmillFadeStart_PSP ) );
			const TUINT8 uiOpacity = TUINT8( fOpacity * 255.0f + 0.5f );
			uiDraws += DrawFamily( a_rRenderer, WINDMILL_TAIL, oWorld, uiOpacity );
			uiDraws += DrawFamily( a_rRenderer, WINDMILL_BLADES, oBlades, uiOpacity );
		}
		else if ( i == WEATHERVANE )
		{
			TMatrix44 oPointer;
			oPointer.Multiply( oWorld, m_oPointerAttachment );
			oPointer.RotateZ( rPlacement.fYaw );
			uiDraws += DrawFamily( a_rRenderer, WEATHERVANE_BASE, oWorld, 255 );
			uiDraws += DrawFamily( a_rRenderer, WEATHERVANE_POINTER, oPointer, 255 );
		}
		else if ( i == WHEEL )
		{
			oWorld.RotateX( -rPlacement.fPhase );
			uiDraws += DrawFamily( a_rRenderer, WATER_WHEEL, oWorld, 255 );
		}
		else
		{
			oWorld.RotateY( -TMath::Sin( rPlacement.fPhase ) * 0.1f );
			uiDraws += DrawFamily( a_rRenderer, BARN_SIGN, oWorld, 255 );
		}
	}
	return uiDraws;
}
