#include "pch.h"
#include "ATreeManager_PSP.h"

#include <File/TFile.h>
#include <Math/TMatrix44.h>
#include <Math/TQuaternion.h>
#include <Platform/PSP/TModelFactory_PSP.h>
#include <Platform/PSP/TTextureFactory_PSP.h>
#include <Toshi/TStringManager.h>

TOSHI_NAMESPACE_USING

static constexpr TCHAR s_szTreeRoot_PSP[] = "local:Data/Terrain/EnvMain/Trees";

TBOOL ATreeManager_PSP::Load()
{
	Unload();
	static_assert( sizeof( Family ) == 12 && sizeof( Material ) == 4 );
	TStringManager::String8Format( m_szPath, TARRAYSIZE( m_szPath ), "%s/trees.pstm", s_szTreeRoot_PSP );
	TFile* pFile = TFile::Create( m_szPath, TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TTRUE;

	TUINT32 aHeader[ 4 ];
	TBOOL bRead = pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	              aHeader[ 0 ] == 0x4d545350 && aHeader[ 1 ] == 1 &&
	              aHeader[ 2 ] > 0 && aHeader[ 2 ] <= MAX_MESHES && aHeader[ 3 ] > 0 && aHeader[ 3 ] <= MAX_TEXTURES;
	if ( bRead )
	{
		const TSIZE uiMaterials = aHeader[ 2 ] * sizeof( Material );
		bRead = pFile->GetSize() == sizeof( aHeader ) + sizeof( m_aFamilies ) + uiMaterials &&
		        pFile->Read( m_aFamilies, sizeof( m_aFamilies ) ) == sizeof( m_aFamilies ) &&
		        pFile->Read( m_aMaterials, uiMaterials ) == uiMaterials;
	}
	pFile->Destroy();
	if ( !bRead )
		return TFALSE;

	TUINT uiCoveredMeshes = 0;
	for ( const Family& rFamily : m_aFamilies )
	{
		if ( rFamily.uiFirstMesh != uiCoveredMeshes || rFamily.uiMeshCount == 0 ||
		     !TMath::IsFinite( rFamily.fGroundOffset ) || !( rFamily.fRadius > 0.0f && rFamily.fRadius <= 100.0f ) )
			return TFALSE;
		uiCoveredMeshes += rFamily.uiMeshCount;
	}
	if ( uiCoveredMeshes != aHeader[ 2 ] )
		return TFALSE;
	for ( TUINT i = 0; i < aHeader[ 2 ]; i++ )
	{
		const Material& rMaterial = m_aMaterials[ i ];
		if ( rMaterial.uiTexture >= aHeader[ 3 ] || rMaterial.uiLODMask == 0 || rMaterial.uiLODMask > 3 ||
		     rMaterial.uiAddressU > TRENDERTEXTUREADDRESS_PSP_CLAMP || rMaterial.uiAddressV > TRENDERTEXTUREADDRESS_PSP_CLAMP )
			return TFALSE;
	}

	const TTextureFactory_PSP oTextureFactory;
	for ( TUINT i = 0; i < aHeader[ 3 ]; i++ )
	{
		TStringManager::String8Format( m_szPath, TARRAYSIZE( m_szPath ), "%s/texture_%u.ptex", s_szTreeRoot_PSP, i );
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
		TStringManager::String8Format( m_szPath, TARRAYSIZE( m_szPath ), "%s/mesh_%u.pmes", s_szTreeRoot_PSP, i );
		if ( !oModelFactory.CreateModelFromFile( m_aModels[ i ], m_szPath ) )
		{
			Unload();
			return TFALSE;
		}
		m_uiMeshCount++;
	}
	return TTRUE;
}

TBOOL ATreeManager_PSP::LoadRow( const TCHAR* a_szRow )
{
	m_uiInstanceCount = 0;
	if ( m_uiMeshCount == 0 )
		return TTRUE;
	static_assert( sizeof( Instance ) == 36 );
	TStringManager::String8Format( m_szPath, TARRAYSIZE( m_szPath ), "%s/%s.pstr", s_szTreeRoot_PSP, a_szRow );
	TFile* pFile = TFile::Create( m_szPath, TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TFALSE;

	TUINT32 aHeader[ 3 ];
	TBOOL bRead = pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	              aHeader[ 0 ] == 0x52545350 && aHeader[ 1 ] == 1 && aHeader[ 2 ] <= MAX_INSTANCES;
	if ( bRead )
	{
		const TSIZE uiBytes = aHeader[ 2 ] * sizeof( Instance );
		bRead = pFile->GetSize() == sizeof( aHeader ) + uiBytes &&
		        ( uiBytes == 0 || pFile->Read( m_aInstances, uiBytes ) == uiBytes );
	}
	pFile->Destroy();
	if ( !bRead )
		return TFALSE;

	for ( TUINT i = 0; i < aHeader[ 2 ]; i++ )
	{
		const Instance& rInstance = m_aInstances[ i ];
		if ( rInstance.uiFamily >= NUM_FAMILIES || !( rInstance.fScale > 0.0f && rInstance.fScale <= 3.0f ) )
			return TFALSE;
		for ( TFLOAT fPosition : rInstance.aPosition )
			if ( !TMath::IsFinite( fPosition ) )
				return TFALSE;
		TFLOAT fLengthSq = 0.0f;
		for ( TFLOAT fComponent : rInstance.aRotation )
			fLengthSq += fComponent * fComponent;
		if ( !( fLengthSq >= 0.99f && fLengthSq <= 1.01f ) )
			return TFALSE;
	}
	m_uiInstanceCount = aHeader[ 2 ];
	m_szPath[ 0 ] = '\0';
	return TTRUE;
}

void ATreeManager_PSP::Unload()
{
	m_uiInstanceCount = 0;
	while ( m_uiMeshCount != 0 )
		m_aModels[ --m_uiMeshCount ].Unload();
	while ( m_uiTextureCount != 0 )
		m_aTextures[ --m_uiTextureCount ].Unload();
}

TUINT ATreeManager_PSP::Render( TRenderInterface_PSP& a_rRenderer, const TRenderCamera_PSP& a_rCamera,
                               TUINT& a_rDraws ) const
{
	a_rDraws = 0;
	if ( m_uiInstanceCount == 0 )
		return 0;

	static constexpr TUINT s_uiRenderLimit = 240;
	static constexpr TFLOAT s_fTreeRangeSq = 110.0f * 110.0f;
	static constexpr TFLOAT s_fHighLODRangeSq = 30.0f * 30.0f;
	static const TMatrix44 s_OriginalTreeWorld = {
		1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
		0.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
	};
	const TVector3 vForward( a_rCamera.aDirection[ 0 ], a_rCamera.aDirection[ 1 ], a_rCamera.aDirection[ 2 ] );
	const TVector3 vUp( a_rCamera.aUp[ 0 ], a_rCamera.aUp[ 1 ], a_rCamera.aUp[ 2 ] );
	TVector3 vRight;
	vRight.CrossProduct( vForward, vUp );
	const TFLOAT fSlopeY = TMath::Tan( TMath::DegToRad( a_rCamera.fFOV * 0.5f ) );
	const TFLOAT fSlopeX = fSlopeY * TFLOAT( TRenderInterface_PSP::SCREEN_WIDTH ) / TRenderInterface_PSP::SCREEN_HEIGHT;
	const TFLOAT fPlaneX = TMath::Sqrt( 1.0f + fSlopeX * fSlopeX );
	const TFLOAT fPlaneY = TMath::Sqrt( 1.0f + fSlopeY * fSlopeY );

	a_rRenderer.BeginWorldModelBatch( a_rCamera );
	TUINT uiTrees = 0;
	for ( TUINT i = 0; i < m_uiInstanceCount && uiTrees < s_uiRenderLimit; i++ )
	{
		const Instance& rTree = m_aInstances[ i ];
		const Family& rFamily = m_aFamilies[ rTree.uiFamily ];
		const TVector3 vOffset( rTree.aPosition[ 0 ] - a_rCamera.aPosition[ 0 ],
		                       -rTree.aPosition[ 2 ] + rFamily.fGroundOffset - a_rCamera.aPosition[ 1 ],
		                       rTree.aPosition[ 1 ] - a_rCamera.aPosition[ 2 ] );
		const TFLOAT fDistanceSq = TVector3::DotProduct( vOffset, vOffset );
		if ( fDistanceSq >= s_fTreeRangeSq )
			continue;
		const TFLOAT fRadius = rTree.fScale * rFamily.fRadius;
		const TFLOAT fDepth = TVector3::DotProduct( vForward, vOffset );
		if ( fDepth + fRadius < a_rCamera.fNear ||
		     TMath::Abs( TVector3::DotProduct( vRight, vOffset ) ) > fDepth * fSlopeX + fRadius * fPlaneX ||
		     TMath::Abs( TVector3::DotProduct( vUp, vOffset ) ) > fDepth * fSlopeY + fRadius * fPlaneY )
			continue;

		TMatrix44 oLocator, oWorld;
		oLocator.SetFromQuaternion( TQuaternion( rTree.aRotation[ 0 ], rTree.aRotation[ 1 ], rTree.aRotation[ 2 ], rTree.aRotation[ 3 ] ) );
		oLocator.SetTranslation( TVector4( rTree.aPosition[ 0 ], rTree.aPosition[ 1 ], rTree.aPosition[ 2 ], 1.0f ) );
		oWorld.Multiply( s_OriginalTreeWorld, oLocator );
		oWorld.Scale( rTree.fScale );
		const TUINT uiLOD = fDistanceSq < s_fHighLODRangeSq ? 1 : 2;
		for ( TUINT mesh = rFamily.uiFirstMesh; mesh < rFamily.uiFirstMesh + rFamily.uiMeshCount; mesh++ )
		{
			const Material& rMaterial = m_aMaterials[ mesh ];
			if ( ( rMaterial.uiLODMask & uiLOD ) == 0 )
				continue;
			const TRenderMaterial_PSP oMaterial = {
				TTRUE, TRENDERTEXTUREFUNCTION_PSP_MODULATE, TRENDERCULLMODE_PSP_NONE, TRENDERALPHAMODE_PSP_MASK,
				TRenderTextureAddress_PSP( rMaterial.uiAddressU ), TRenderTextureAddress_PSP( rMaterial.uiAddressV ),
			};
			a_rRenderer.DrawWorldModel( m_aModels[ mesh ], oWorld, oMaterial, &m_aTextures[ rMaterial.uiTexture ] );
			a_rDraws++;
		}
		uiTrees++;
	}
	return uiTrees;
}
