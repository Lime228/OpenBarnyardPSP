#pragma once

#include "ASimModel_PSP.h"

#include <Math/TVector2.h>

struct ASimStart_PSP;
class ATerrainCollision_PSP;

class ASimPlayer_PSP
{
public:
	enum Action
	{
		ACTION_NONE,
		ACTION_KICK,
		ACTION_PICKUP,
	};

	TBOOL Load( const ASimStart_PSP& a_rStart, TUINT a_uiGender, TUINT a_uiCostume, const Toshi::TSkinLighting_PSP* a_pLighting );
	void Unload();
	void StopMovement() { m_fSpeed = 0.0f; }
	TBOOL StartAction( Action a_eAction );
	TBOOL HasAction() const { return m_eAction != ACTION_NONE; }
	void SetPlacement( const Toshi::TVector4& a_rPosition, const Toshi::TVector4& a_rFacing );
	TBOOL Update( TFLOAT a_fDeltaTime, const Toshi::TVector2& a_rStick, const Toshi::TRenderCamera_PSP& a_rCamera,
	              const ATerrainCollision_PSP& a_rCollision );
	TUINT Render( Toshi::TRenderInterface_PSP& a_rRenderer, const Toshi::TRenderCamera_PSP& a_rCamera,
	              TUINT& a_rLightMapDraws ) const;
	const TCHAR* GetFailedPath() const { return m_szPath; }
	const Toshi::TVector4& GetPosition() const { return m_vPosition; }
	const Toshi::TVector4& GetFacing() const { return m_vFacing; }
	TBOOL GetUdderPosition( Toshi::TVector4& a_rPosition ) const { return m_Model.GetBonePosition( "cb_udder", a_rPosition ); }
	TFLOAT GetMeasuredSpeed() const { return m_fMeasuredSpeed; }
	TUINT GetMotion() const { return m_eMotion; }
	TUINT GetTerrainContactCount() const { return m_uiTerrainContacts; }
	TUINT GetTerrainSlideCount() const { return m_uiTerrainSlides; }
	TUINT GetTreeContactCount() const { return m_uiTreeContacts; }
	TINT GetLastTreeLocator() const { return m_iLastTreeLocator; }
	TBOOL HasSteering() const { return m_bHasSteering; }
	TBOOL HasLighting() const { return m_Model.HasLighting(); }

private:
	enum Motion : TUINT
	{
		MOTION_IDLE,
		MOTION_WALK,
		MOTION_RUN,
		NUM_MOTIONS
	};

	struct SteerTraits
	{
		TFLOAT fRadius;
		TFLOAT fAcc;
		TFLOAT fDec;
		TFLOAT fTurningAcc;
		TFLOAT fTurningDec;
		TFLOAT fNHolonomicRate;
		TFLOAT fLogicalWalkSpeed;
		TFLOAT fLogicalRunSpeed;
		TFLOAT fAnimatedWalkSpeed;
		TFLOAT fAnimatedRunSpeed;
		TFLOAT fMaxAesWalkSpeed;
	};

	TBOOL LoadAssets( const TCHAR* a_szRoot, TUINT a_uiCostume );
	void UpdateMovement( TFLOAT a_fDeltaTime, const Toshi::TVector2& a_rStick, const Toshi::TRenderCamera_PSP& a_rCamera,
	                     const ATerrainCollision_PSP& a_rCollision );
	void UpdateTurning( TFLOAT a_fStep );
	TBOOL UpdatePose();

	ASimModel_PSP m_Model;
	Toshi::TAnimationClip_PSP m_aClips[ NUM_MOTIONS ];
	Toshi::TAnimationClip_PSP m_ActionClip;
	Toshi::TVector4 m_vPosition;
	Toshi::TVector4 m_vFacing;
	Toshi::TVector4 m_vDesiredFacing;
	SteerTraits m_SteerTraits = {};
	TFLOAT m_fSpeed = 0.0f;
	TFLOAT m_fTurnSpeed = 0.0f;
	TFLOAT m_fMeasuredSpeed = 0.0f;
	TUINT m_uiTerrainContacts = 0;
	TUINT m_uiTerrainSlides = 0;
	TUINT m_uiTreeContacts = 0;
	TINT m_iLastTreeLocator = -1;
	TFLOAT m_fAnimationTime = 0.0f;
	Motion m_eMotion = MOTION_IDLE;
	TBOOL m_bHasSteering = TFALSE;
	Action m_eAction = ACTION_NONE;
	TFLOAT m_fActionTime = 0.0f;
	TCHAR m_szModelRoot[ 32 ] = {};
	TCHAR m_szPath[ 88 ] = {};
};
