#include "ToshiPCH.h"
#include "TSkinningBuffer_PSP.h"
#include "TAnimationMemory_PSP.h"

#include "Math/TMathInline.h"
#include "Math/TMatrix44.h"
#include "Math/TQuaternion.h"

#include <pspkernel.h>

TOSHI_NAMESPACE_START

static void TSkinningMakeMatrix_PSP( TMatrix44& a_rMatrix, const TSkeletonTransform_PSP& a_rPose )
{
	const TFLOAT* pRotation = a_rPose.aRotation;
	const TFLOAT* pTranslation = a_rPose.aTranslation;
	a_rMatrix.SetFromQuaternion( TQuaternion( pRotation[ 0 ], pRotation[ 1 ], pRotation[ 2 ], pRotation[ 3 ] ) );
	a_rMatrix.SetTranslation( TVector4( pTranslation[ 0 ], pTranslation[ 1 ], pTranslation[ 2 ], 1.0f ) );
}

static void TSkinningMakeInverse_PSP( TMatrix44& a_rMatrix, const TSkeletonTransform_PSP& a_rPose )
{
	const TFLOAT* pRotation = a_rPose.aRotation;
	const TFLOAT* pTranslation = a_rPose.aTranslation;
	a_rMatrix.SetFromQuaternion( TQuaternion( -pRotation[ 0 ], -pRotation[ 1 ], -pRotation[ 2 ], pRotation[ 3 ] ) );
	TVector3 vecPosition;
	TMatrix44::RotateVector( vecPosition, a_rMatrix, TVector3( -pTranslation[ 0 ], -pTranslation[ 1 ], -pTranslation[ 2 ] ) );
	a_rMatrix.SetTranslation( TVector4( vecPosition.x, vecPosition.y, vecPosition.z, 1.0f ) );
}

TSkinningBuffer_PSP::TSkinningBuffer_PSP()
    : m_pModel( TNULL )
    , m_pSkeleton( TNULL )
    , m_uiActiveBuffer( 2 )
    , m_uiBoneCount( 0 )
    , m_uiReservedVertices( 0 )
{
}

TSkinningBuffer_PSP::~TSkinningBuffer_PSP()
{
	Destroy();
}

TBOOL TSkinningBuffer_PSP::Create( const TModel_PSP* a_pModel, const TSkeleton_PSP* a_pSkeleton, TBOOL a_bKeepNormals )
{
	Destroy();
	if ( a_pModel == TNULL || a_pSkeleton == TNULL || !a_pModel->IsLoaded() || !a_pSkeleton->IsLoaded() ||
	     a_pModel->GetFormat() != TMODELFORMAT_PSP_SKIN_TEXTURE_COLOUR_XYZ ||
	     !m_BindPose.Create( a_pSkeleton ) )
	{
		return TFALSE;
	}

	const TVertexPoolResource_PSP& rSource = a_pModel->GetVertices();
	const auto* pVertices = static_cast<const TModelSkinTextureVertex_PSP*>( rSource.GetData() );
	for ( TUINT16 i = 0; i < rSource.GetNumVertices(); i++ )
	{
		for ( TUINT32 influence = 0; influence < 2; influence++ )
		{
			if ( pVertices[ i ].aBoneWeights[ influence ] != 0 &&
			     pVertices[ i ].aBoneIndices[ influence ] >= a_pSkeleton->GetBoneCount() )
			{
				Destroy();
				return TFALSE;
			}
		}
	}
	if ( !TAnimationMemory_PSP::ReserveSkinning( rSource.GetNumVertices() ) )
	{
		Destroy();
		return TFALSE;
	}
	m_uiReservedVertices = rSource.GetNumVertices();

	const TUINT16 uiVertexSize = a_bKeepNormals && a_pModel->HasNormals() ?
	    sizeof( TModelNormalTextureVertex_PSP ) : sizeof( TModelTextureVertex_PSP );
	if ( !m_aVertices[ 0 ].Create( uiVertexSize, rSource.GetNumVertices() ) ||
	     !m_aVertices[ 1 ].Create( uiVertexSize, rSource.GetNumVertices() ) )
	{
		Destroy();
		return TFALSE;
	}

	m_pModel = a_pModel;
	m_pSkeleton = a_pSkeleton;
	m_uiBoneCount = TUINT8( a_pSkeleton->GetBoneCount() );
	return TTRUE;
}

void TSkinningBuffer_PSP::Destroy()
{
	m_aVertices[ 1 ].Destroy();
	m_aVertices[ 0 ].Destroy();
	m_BindPose.Destroy();
	if ( m_uiReservedVertices != 0 )
		TAnimationMemory_PSP::ReleaseSkinning( m_uiReservedVertices );
	m_pModel = TNULL;
	m_pSkeleton = TNULL;
	m_uiActiveBuffer = 2;
	m_uiBoneCount = 0;
	m_uiReservedVertices = 0;
	m_fRadius = 0.0f;
}

static TFLOAT TSkinningNormalComponent_PSP( TUINT32 a_uiComponent )
{
	return TFLOAT( TINT8( TUINT8( a_uiComponent ) ) ) * ( 1.0f / 127.0f );
}

TBOOL TSkinningBuffer_PSP::Skin( const TSkeletonInstance_PSP& a_rInstance, const TSkinLighting_PSP* a_pLighting )
{
	if ( !IsCreated() || a_rInstance.GetSkeleton() != m_pSkeleton || m_pSkeleton->GetBoneCount() != m_uiBoneCount )
		return TFALSE;
	const TUINT64 uiStartTime = sceKernelGetSystemTimeWide();
	const TBOOL bLit = a_pLighting != TNULL && m_pModel->HasNormals();
	const TBOOL bKeepNormals = m_aVertices[ 0 ].GetVertexSize() == sizeof( TModelNormalTextureVertex_PSP );

	// One current-pose times inverse-bind matrix per bone for all vertices in the mesh.
	TMatrix44 aSkinMatrices[ TSkeletonDataHeader_PSP::MAX_BONE_COUNT ];
	TVector3 aBindLightDirections[ TSkeletonDataHeader_PSP::MAX_BONE_COUNT ];
	TVector3 vColourRange;
	if ( bLit )
		vColourRange.Set( a_pLighting->vLightColour.x - a_pLighting->vAmbientColour.x,
		                  a_pLighting->vLightColour.y - a_pLighting->vAmbientColour.y,
		                  a_pLighting->vLightColour.z - a_pLighting->vAmbientColour.z );
	for ( TUINT32 i = 0; i < m_pSkeleton->GetBoneCount(); i++ )
	{
		TMatrix44 oCurrent, oInverseBind;
		TSkinningMakeMatrix_PSP( oCurrent, *a_rInstance.GetBoneTransform( i ) );
		TSkinningMakeInverse_PSP( oInverseBind, *m_BindPose.GetBoneTransform( i ) );
		aSkinMatrices[ i ].Multiply( oCurrent, oInverseBind );
		if ( bLit && !bKeepNormals )
		{
			// Move the light into bind space once per bone for dot(weighted normal, light).
			const TMatrix44& rSkin = aSkinMatrices[ i ];
			aBindLightDirections[ i ].Set(
			    TVector3::DotProduct( rSkin.AsBasisVector3( BASISVECTOR_RIGHT ), a_pLighting->vDirection ),
			    TVector3::DotProduct( rSkin.AsBasisVector3( BASISVECTOR_UP ), a_pLighting->vDirection ),
			    TVector3::DotProduct( rSkin.AsBasisVector3( BASISVECTOR_FORWARD ), a_pLighting->vDirection )
			);
		}
	}

	const TUINT8 uiTargetBuffer = m_uiActiveBuffer == 0 ? 1 : 0;
	TBYTE* pRawOutput = m_aVertices[ uiTargetBuffer ].Lock();
	if ( pRawOutput == TNULL )
		return TFALSE;

	const TVertexPoolResource_PSP& rSource = m_pModel->GetVertices();
	const auto* pInput = static_cast<const TModelSkinTextureVertex_PSP*>( rSource.GetData() );
	TFLOAT fRadiusSq = 0.0f;
	for ( TUINT16 i = 0; i < rSource.GetNumVertices(); i++ )
	{
		const TModelSkinTextureVertex_PSP& rInput = pInput[ i ];
		TUINT32 uiColour = rInput.uiColour;
		const TVector3 vBindPoint( rInput.fX, rInput.fY, rInput.fZ );
		TVector3 vPosition( 0.0f, 0.0f, 0.0f );
		TVector3 vNormal( 0.0f, 0.0f, 0.0f );
		TVector3 vBindNormal;
		TFLOAT fDiffuse = 0.0f;
		if ( bLit || bKeepNormals )
		{
			const TUINT32 uiNormal = rInput.uiPackedNormal;
			vBindNormal.Set( TSkinningNormalComponent_PSP( uiNormal ),
			                 TSkinningNormalComponent_PSP( uiNormal >> 8 ),
			                 TSkinningNormalComponent_PSP( uiNormal >> 16 ) );
		}
		for ( TUINT32 influence = 0; influence < 2; influence++ )
		{
			const TUINT8 uiWeight = rInput.aBoneWeights[ influence ];
			if ( uiWeight == 0 )
				continue;
			const TUINT8 uiBone = rInput.aBoneIndices[ influence ];
			TVector3 vPoint;
			const TMatrix44& rSkin = aSkinMatrices[ uiBone ];
			TMatrix44::TransformVector( vPoint, rSkin, vBindPoint );
			const TFLOAT fWeight = TFLOAT( uiWeight ) * ( 1.0f / 255.0f );
			vPosition.x += vPoint.x * fWeight;
			vPosition.y += vPoint.y * fWeight;
			vPosition.z += vPoint.z * fWeight;
			if ( bKeepNormals )
			{
				TVector3 vRotatedNormal;
				TMatrix44::RotateVector( vRotatedNormal, rSkin, vBindNormal );
				vNormal.x += vRotatedNormal.x * fWeight;
				vNormal.y += vRotatedNormal.y * fWeight;
				vNormal.z += vRotatedNormal.z * fWeight;
			}
			else if ( bLit )
				fDiffuse += TVector3::DotProduct( vBindNormal, aBindLightDirections[ uiBone ] ) * fWeight;
		}
		if ( bLit )
		{
			if ( bKeepNormals )
				fDiffuse = TVector3::DotProduct( vNormal, a_pLighting->vDirection );
			TMath::Clip( fDiffuse, 0.0f, 1.0f );
			const TVector3& rAmbient = a_pLighting->vAmbientColour;
			const TUINT32 uiRed = TUINT32( TFLOAT( uiColour & 0xff ) * ( rAmbient.x + fDiffuse * vColourRange.x ) + 0.5f );
			const TUINT32 uiGreen = TUINT32( TFLOAT( ( uiColour >> 8 ) & 0xff ) * ( rAmbient.y + fDiffuse * vColourRange.y ) + 0.5f );
			const TUINT32 uiBlue = TUINT32( TFLOAT( ( uiColour >> 16 ) & 0xff ) * ( rAmbient.z + fDiffuse * vColourRange.z ) + 0.5f );
			uiColour = ( uiColour & 0xff000000 ) | ( uiBlue << 16 ) | ( uiGreen << 8 ) | uiRed;
		}
		if ( bKeepNormals )
		{
			auto* pOutput = reinterpret_cast<TModelNormalTextureVertex_PSP*>( pRawOutput );
			pOutput[ i ] = { rInput.fU, rInput.fV, uiColour, { vNormal.x, vNormal.y, vNormal.z },
			                 vPosition.x, vPosition.y, vPosition.z };
			fRadiusSq = TMath::Max( fRadiusSq, TVector3::DotProduct( vPosition, vPosition ) );
		}
		else
			reinterpret_cast<TModelTextureVertex_PSP*>( pRawOutput )[ i ] =
			    { rInput.fU, rInput.fV, uiColour, vPosition.x, vPosition.y, vPosition.z };
	}

	m_aVertices[ uiTargetBuffer ].Unlock( rSource.GetNumVertices() );
	m_uiActiveBuffer = uiTargetBuffer;
	m_fRadius = bKeepNormals ? TMath::Sqrt( fRadiusSq ) : 0.0f;
	TAnimationMemory_PSP::RecordSkinTime( sceKernelGetSystemTimeWide() - uiStartTime );
	return TTRUE;
}

const TVertexPoolResource_PSP* TSkinningBuffer_PSP::GetVertices() const
{
	return m_uiActiveBuffer < 2 ? &m_aVertices[ m_uiActiveBuffer ] : TNULL;
}

TOSHI_NAMESPACE_END
