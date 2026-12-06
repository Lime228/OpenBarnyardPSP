#pragma once

#include "ASimModel_PSP.h"

class ASimAnimal_PSP
{
public:
	TBOOL Load( const TCHAR* a_szName, TUINT a_uiTier, const Toshi::TSkinLighting_PSP* a_pLighting );
	TBOOL LoadModel( const TCHAR* a_szRoot, const Toshi::TVector4& a_rPosition, const Toshi::TVector4& a_rFacing,
	                 TBOOL a_bHasMarker = TFALSE, const Toshi::TSkinLighting_PSP* a_pLighting = TNULL );
	void Unload();
	void SetPlacement( const Toshi::TVector4& a_rPosition, const Toshi::TVector4& a_rFacing );
	TBOOL Update( TFLOAT a_fDeltaTime, const Toshi::TVector4& a_rPlayerPosition );
	TUINT Render( Toshi::TRenderInterface_PSP& a_rRenderer, const Toshi::TRenderCamera_PSP& a_rCamera,
	              TUINT& a_rLightMapDraws ) const;
	TBOOL RenderMarker( Toshi::TRenderInterface_PSP& a_rRenderer, const Toshi::TRenderCamera_PSP& a_rCamera ) const;
	const TCHAR* GetFailedPath() const { return m_szPath; }
	TBOOL IsLoaded() const { return m_bLoaded; }
	TBOOL HasLighting() const { return m_Model.HasLighting(); }
	TBOOL IsNearby() const { return m_bNearby; }
	const Toshi::TVector4& GetPosition() const { return m_vPosition; }
	const Toshi::TVector4& GetFacing() const { return m_vFacing; }
	TUINT GetPoseUpdates() const { return m_uiPoseUpdates; }

private:
	TBOOL LoadMarker( const TCHAR* a_szRoot );

	ASimModel_PSP m_Model;
	Toshi::TAnimationClip_PSP m_Idle;
	Toshi::TModel_PSP m_MarkerModel;
	Toshi::T2Texture m_MarkerTexture;
	Toshi::TVector4 m_vPosition = Toshi::TVector4::VEC_ZERO;
	Toshi::TVector4 m_vFacing = Toshi::TVector4::VEC_NEGZ;
	TFLOAT m_fIdleTime = 0.0f;
	TFLOAT m_fMarkerTime = 0.0f;
	TFLOAT m_fMarkerHeight = 0.0f;
	TUINT m_uiIdleFrame = 0;
	TUINT m_uiPoseUpdates = 0;
	TBOOL m_bLoaded = TFALSE;
	TBOOL m_bNearby = TFALSE;
	TCHAR m_szPath[ 88 ] = {};
};
