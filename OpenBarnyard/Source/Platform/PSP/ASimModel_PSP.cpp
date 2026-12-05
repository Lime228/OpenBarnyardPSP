#include "pch.h"
#include "ASimModel_PSP.h"

#include <File/TFile.h>
#include <Platform/PSP/TModelFactory_PSP.h>
#include <Platform/PSP/TSkeletonFactory_PSP.h>
#include <Platform/PSP/TTextureFactory_PSP.h>
#include <Toshi/TStringManager.h>

TOSHI_NAMESPACE_USING

static TBOOL AReadSkinLightBinding_PSP( const TCHAR* a_szPath, TUINT a_uiCostume, TUINT a_uiCostumeCount,
                                      TINT ( &a_rProfiles )[ ASimModel_PSP::NUM_MESHES ] )
{
	TFile* pFile = TFile::Create( a_szPath, TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TTRUE;

	TUINT32 aHeader[ 3 ];
	TUINT8 aProfiles[ 7 ][ ASimModel_PSP::NUM_MESHES ];
	const TSIZE uiBindingBytes = a_uiCostumeCount * sizeof( aProfiles[ 0 ] );
	const TBOOL bRead = a_uiCostume < a_uiCostumeCount && a_uiCostumeCount <= TARRAYSIZE( aProfiles ) &&
	                    pFile->GetSize() == sizeof( aHeader ) + uiBindingBytes &&
	                    pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	                    aHeader[ 0 ] == 0x4d4c5350 && aHeader[ 1 ] == 1 && aHeader[ 2 ] == a_uiCostumeCount &&
	                    pFile->Read( aProfiles, uiBindingBytes ) == uiBindingBytes;
	pFile->Destroy();
	if ( !bRead )
		return TFALSE;
	for ( TSIZE i = 0; i < TARRAYSIZE( a_rProfiles ); i++ )
		a_rProfiles[ i ] = aProfiles[ a_uiCostume ][ i ];
	return TTRUE;
}

TBOOL ASimModel_PSP::LoadRig( const TCHAR* a_szRoot, TCHAR* a_szPath, TSIZE a_uiPathCapacity )
{
	const TSkeletonFactory_PSP oFactory;
	TStringManager::String8Format( a_szPath, a_uiPathCapacity, "%s/skeleton.pskl", a_szRoot );
	return oFactory.CreateSkeletonFromFile( m_Skeleton, a_szPath ) && m_Pose.Create( &m_Skeleton );
}

TBOOL ASimModel_PSP::LoadMeshes( const TCHAR* a_szRoot, TCHAR* a_szPath, TSIZE a_uiPathCapacity,
                               TINT a_iCostumeMesh, TUINT a_uiCostume )
{
	const TModelFactory_PSP oModelFactory;
	const TTextureFactory_PSP oTextureFactory;
	TUINT uiMeshCount = NUM_MESHES;
	TStringManager::String8Format( a_szPath, a_uiPathCapacity, "%s/mesh-count.psmc", a_szRoot );
	if ( TFile* pFile = TFile::Create( a_szPath, TFILEMODE_READ | TFILEMODE_NOBUFFER ) )
	{
		TUINT32 aHeader[ 2 ];
		const TBOOL bRead = pFile->GetSize() == sizeof( aHeader ) &&
		                    pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
		                    aHeader[ 0 ] == 0x434d5350 && aHeader[ 1 ] > 0 && aHeader[ 1 ] <= NUM_MESHES;
		pFile->Destroy();
		if ( !bRead || a_iCostumeMesh >= TINT( aHeader[ 1 ] ) )
			return TFALSE;
		uiMeshCount = aHeader[ 1 ];
	}
	TINT aLightProfiles[ NUM_MESHES ] = { -1, -1 };
	if ( m_pLighting != TNULL )
	{
		TStringManager::String8Format( a_szPath, a_uiPathCapacity, "%s/skin-light.pslm", a_szRoot );
		if ( !AReadSkinLightBinding_PSP( a_szPath, a_uiCostume, a_iCostumeMesh >= 0 ? 7 : 1, aLightProfiles ) )
			return TFALSE;
	}
	for ( TUINT i = 0; i < uiMeshCount; i++ )
	{
		TStringManager::String8Format( a_szPath, a_uiPathCapacity, "%s/mesh-%03u.pmes", a_szRoot, i );
		if ( !oModelFactory.CreateModelFromFile( m_aModels[ i ], a_szPath ) )
			return TFALSE;
		const TBOOL bUseLightMaps = aLightProfiles[ i ] >= 0 && m_aModels[ i ].HasNormals();
		if ( bUseLightMaps )
		{
			const TUINT uiProfile = TUINT( aLightProfiles[ i ] );
			TStringManager::String8Format( a_szPath, a_uiPathCapacity, "local:Data/Lighting/Skin/shadow-%02u.ptex", uiProfile );
			if ( !oTextureFactory.CreateTextureFromFile( m_aShadowMaps[ i ], a_szPath ) )
				return TFALSE;
			TStringManager::String8Format( a_szPath, a_uiPathCapacity, "local:Data/Lighting/Skin/highlight-%02u.ptex", uiProfile );
			if ( !oTextureFactory.CreateTextureFromFile( m_aHighlightMaps[ i ], a_szPath ) )
				return TFALSE;
		}
		if ( !m_aSkins[ i ].Create( &m_aModels[ i ], &m_Skeleton, bUseLightMaps ) )
			return TFALSE;

		if ( TINT( i ) == a_iCostumeMesh )
			TStringManager::String8Format( a_szPath, a_uiPathCapacity, "%s/costume-%u.ptex", a_szRoot, a_uiCostume );
		else
			TStringManager::String8Format( a_szPath, a_uiPathCapacity, "%s/mesh-%03u.ptex", a_szRoot, i );
		if ( !oTextureFactory.CreateTextureFromFile( m_aTextures[ i ], a_szPath ) )
			return TFALSE;
	}
	m_uiMeshCount = uiMeshCount;
	return TTRUE;
}

void ASimModel_PSP::Unload()
{
	for ( TUINT i = 0; i < NUM_MESHES; i++ )
	{
		m_aSkins[ i ].Destroy();
		m_aModels[ i ].Unload();
		m_aTextures[ i ].Unload();
		m_aShadowMaps[ i ].Unload();
		m_aHighlightMaps[ i ].Unload();
	}
	m_Pose.Destroy();
	m_Skeleton.Unload();
	m_pLighting = TNULL;
	m_uiMeshCount = 0;
}

TBOOL ASimModel_PSP::HasLighting() const
{
	if ( m_pLighting == TNULL || m_uiMeshCount == 0 )
		return TFALSE;
	for ( TUINT i = 0; i < m_uiMeshCount; i++ )
	{
		if ( !m_aModels[ i ].HasNormals() )
			return TFALSE;
	}
	return TTRUE;
}

void ASimModel_PSP::SetTransform( const TVector4& a_rPosition, const TVector4& a_rFacing )
{
	// AModelInstance::CreateRotationFromDirection for an upright unit.
	TVector4 vForward;
	vForward.Negate3( a_rFacing );
	vForward.NormaliseXZ();
	TVector4 vRight;
	vRight.CrossProduct( vForward, TVector4::VEC_NEGY );
	vRight.Normalise();
	TVector4 vUp;
	vUp.CrossProduct( vRight, vForward );
	vUp.Normalise();
	m_World.Identity();
	m_World.SetBasisVector4( BASISVECTOR_RIGHT, TVector4( vRight.x, vRight.y, vRight.z, 0.0f ) );
	m_World.SetBasisVector4( BASISVECTOR_UP, TVector4( vForward.x, vForward.y, vForward.z, 0.0f ) );
	m_World.SetBasisVector4( BASISVECTOR_FORWARD, TVector4( vUp.x, vUp.y, vUp.z, 0.0f ) );
	m_World.SetTranslation( a_rPosition );
}

TBOOL ASimModel_PSP::GetBonePosition( const TCHAR* a_szBone, TVector4& a_rPosition ) const
{
	const TSkeletonTransform_PSP* pTransform = m_Pose.GetBoneTransform( a_szBone );
	if ( pTransform == TNULL )
		return TFALSE;
	const TFLOAT* pTranslation = pTransform->aTranslation;
	const TVector4 vLocal( pTranslation[ 0 ], pTranslation[ 1 ], pTranslation[ 2 ], 1.0f );
	TMatrix44::TransformVector( a_rPosition, m_World, vLocal );
	return TTRUE;
}

TBOOL ASimModel_PSP::UpdatePose( const TAnimationClip_PSP& a_rClip, TUINT a_uiTimeMilliseconds )
{
	if ( !m_Pose.SetAnimationPose( a_rClip, a_uiTimeMilliseconds ) )
		return TFALSE;
	TSkinLighting_PSP oLighting;
	if ( m_pLighting != TNULL )
	{
		oLighting = *m_pLighting;
		oLighting.vDirection.Set(
		    TVector3::DotProduct( m_World.AsBasisVector3( BASISVECTOR_RIGHT ), m_pLighting->vDirection ),
		    TVector3::DotProduct( m_World.AsBasisVector3( BASISVECTOR_UP ), m_pLighting->vDirection ),
		    TVector3::DotProduct( m_World.AsBasisVector3( BASISVECTOR_FORWARD ), m_pLighting->vDirection )
		);
	}
	for ( TUINT i = 0; i < m_uiMeshCount; i++ )
	{
		if ( !m_aSkins[ i ].Skin( m_Pose, m_pLighting != TNULL ? &oLighting : TNULL ) )
			return TFALSE;
	}
	return TTRUE;
}

TUINT ASimModel_PSP::Render( TRenderInterface_PSP& a_rRenderer, const TRenderCamera_PSP& a_rCamera, TUINT& a_rLightMapDraws ) const
{
	static const TRenderMaterial_PSP s_Material = {
		TTRUE, TRENDERTEXTUREFUNCTION_PSP_MODULATE, TRENDERCULLMODE_PSP_NONE, TRENDERALPHAMODE_PSP_OPAQUE,
		TRENDERTEXTUREADDRESS_PSP_WRAP, TRENDERTEXTUREADDRESS_PSP_WRAP,
	};
	TUINT uiDraws = 0;
	for ( TUINT i = 0; i < m_uiMeshCount; i++ )
	{
		const auto* pVertices = m_aSkins[ i ].GetVertices();
		if ( pVertices == TNULL )
			continue;
		TRenderSkinLightMaps_PSP oLightMaps;
		const TBOOL bHasMaps = m_pLighting != TNULL && m_aShadowMaps[ i ].GetImageData() != TNULL;
		if ( bHasMaps )
			oLightMaps = { &m_aShadowMaps[ i ], &m_aHighlightMaps[ i ], m_pLighting->vDirection, m_aSkins[ i ].GetRadius() };
		TBOOL bMapsDrawn;
		if ( a_rRenderer.DrawSkinnedModel( m_aModels[ i ], *pVertices, m_World, s_Material, &m_aTextures[ i ], a_rCamera,
		                                 bHasMaps ? &oLightMaps : TNULL, &bMapsDrawn ) )
			uiDraws++;
		if ( bMapsDrawn )
			a_rLightMapDraws++;
	}
	return uiDraws;
}
