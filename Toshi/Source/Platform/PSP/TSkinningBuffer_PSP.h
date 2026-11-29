#pragma once

#include "TModel_PSP.h"
#include "TSkeletonInstance_PSP.h"
#include "Math/TVector3.h"

TOSHI_NAMESPACE_START

struct TSkinLighting_PSP
{
	TVector3 vDirection;
	TVector3 vAmbientColour;
	TVector3 vLightColour;
};

class TSkinningBuffer_PSP
{
public:
	TSkinningBuffer_PSP();
	~TSkinningBuffer_PSP();

	TBOOL Create( const TModel_PSP* a_pModel, const TSkeleton_PSP* a_pSkeleton, TBOOL a_bKeepNormals = TFALSE );
	void  Destroy();
	TBOOL Skin( const TSkeletonInstance_PSP& a_rInstance, const TSkinLighting_PSP* a_pLighting = TNULL );

	const TVertexPoolResource_PSP* GetVertices() const;
	TFLOAT GetRadius() const { return m_fRadius; }
	TBOOL IsCreated() const { return m_pModel != TNULL && m_pSkeleton != TNULL; }

private:
	const TModel_PSP*      m_pModel;
	const TSkeleton_PSP*   m_pSkeleton;
	TSkeletonInstance_PSP  m_BindPose;
	TVertexPoolResource_PSP m_aVertices[ 2 ];
	TUINT8                  m_uiActiveBuffer;
	TUINT8                  m_uiBoneCount;
	TUINT16                 m_uiReservedVertices;
	TFLOAT                  m_fRadius = 0.0f;
};

TOSHI_NAMESPACE_END
