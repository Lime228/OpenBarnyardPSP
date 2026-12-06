#include "pch.h"
#include "AOtisPestSquirt_PSP.h"

#include "ATerrainCollision_PSP.h"
#include "Locale/ALocaleManager.h"

#include <File/TFile.h>
#include <Math/TMathInline.h>
#include <Toshi/TStringManager.h>

TOSHI_NAMESPACE_USING

static constexpr TCHAR s_szPestSquirt_PSP[] = "local:Data/Quests/OtisPestSquirt/pest-squirt.psop";

const TCHAR* AOtisPestSquirt_PSP::GetDataPath()
{
	return s_szPestSquirt_PSP;
}

TBOOL AOtisPestSquirt_PSP::Load()
{
	Unload();
	TFile* pFile = TFile::Create( GetDataPath(), TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TFALSE;
	static_assert( sizeof( Actor ) == 48 );
	static_assert( sizeof( Data ) == 28 );
	TUINT32 aHeader[ 2 ];
	Data oData;
	const TBOOL bRead = pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	                    aHeader[ 0 ] == 0x504f5350 && aHeader[ 1 ] == 1 &&
	                    pFile->Read( &oData, sizeof( oData ) ) == sizeof( oData ) &&
	                    oData.uiActors <= MAX_ACTORS && oData.uiRequired > 0 && oData.uiRequired <= oData.uiActors &&
	                    pFile->GetSize() == sizeof( aHeader ) + sizeof( oData ) + oData.uiActors * sizeof( Actor ) &&
	                    pFile->Read( m_aActors, oData.uiActors * sizeof( Actor ) ) == oData.uiActors * sizeof( Actor );
	pFile->Destroy();
	if ( !bRead || oData.uiSpeaker == 0 || oData.uiSpeaker >= TUINT( ALocaleManager::Interface()->GetNumStrings() ) ||
	     oData.uiReminder == 0 || oData.uiSuccess == 0 || oData.uiReminder == oData.uiSuccess ||
	     oData.uiIconWidth == 0 || oData.uiIconWidth > 512 || oData.uiIconHeight == 0 || oData.uiIconHeight > 512 )
		return TFALSE;
	for ( TUINT i = 0; i < oData.uiActors; i++ )
	{
		const Actor& rActor = m_aActors[ i ];
		TUINT uiNameLength = 0;
		for ( const TCHAR c : rActor.szName )
		{
			if ( c == '\0' )
				break;
			if ( !( ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) || c == '_' ) )
				return TFALSE;
			uiNameLength++;
		}
		const TFLOAT fFacing = rActor.fFacingX * rActor.fFacingX + rActor.fFacingZ * rActor.fFacingZ;
		if ( uiNameLength == 0 || uiNameLength == sizeof( rActor.szName ) || !TMath::IsFinite( rActor.vPosition.MagnitudeSq() ) ||
		     !( fFacing >= 0.9f && fFacing <= 1.1f && rActor.fRadius > 0.0f && rActor.fRadius <= 2.0f &&
		        rActor.fHeight > 0.0f && rActor.fHeight <= 3.0f ) || rActor.uiSnapToGround > 1 )
			return TFALSE;
	}
	m_Data = oData;
	return TTRUE;
}

void AOtisPestSquirt_PSP::Unload()
{
	for ( Resident& rResident : m_aResidents )
	{
		rResident.oAnimal.Unload();
		rResident.oShadow = {};
		rResident.uiActor = MAX_ACTORS;
	}
	m_Data = {};
	m_uiRejected = 0;
	m_szFailedPath[ 0 ] = '\0';
	Begin();
}

void AOtisPestSquirt_PSP::RecordHits( TUINT a_uiHits )
{
	TUINT uiNew = a_uiHits & ~m_uiHits;
	m_uiHits |= a_uiHits;
	while ( uiNew != 0 )
	{
		m_uiCount++;
		uiNew &= uiNew - 1;
	}
}

TUINT AOtisPestSquirt_PSP::GetTargets( AMilkSquirtProjectileLauncher_PSP::Target ( &a_rTargets )[ MAX_RESIDENT ] ) const
{
	TUINT uiTargets = 0;
	for ( const Resident& rResident : m_aResidents )
	{
		if ( rResident.uiActor == MAX_ACTORS || !rResident.oAnimal.IsNearby() )
			continue;
		const Actor& rActor = m_aActors[ rResident.uiActor ];
		a_rTargets[ uiTargets++ ] = { rResident.oAnimal.GetPosition(), rActor.fRadius, rActor.fHeight, TUINT( BITFLAG( rResident.uiActor ) ) };
	}
	return uiTargets;
}

TBOOL AOtisPestSquirt_PSP::Update( TFLOAT a_fDeltaTime, const TVector4& a_rPosition, const ATerrainCollision_PSP& a_rTerrain,
                                 const AShadowManager_PSP& a_rShadows )
{
	if ( !IsLoaded() )
		return TTRUE;
	TUINT auiNearest[ MAX_RESIDENT ];
	TUINT uiWantedMask = 0;
	for ( TUINT& rNearest : auiNearest )
	{
		TFLOAT fNearestSq = 24.0f * 24.0f;
		rNearest = MAX_ACTORS;
		for ( TUINT i = 0; i < m_Data.uiActors; i++ )
		{
			if ( ( ( uiWantedMask | m_uiRejected ) & BITFLAG( i ) ) != 0 )
				continue;
			const TFLOAT fDistanceSq = TVector4::DistanceSqXZ( a_rPosition, TVector4( m_aActors[ i ].vPosition ) );
			if ( fDistanceSq < fNearestSq )
			{
				rNearest = i;
				fNearestSq = fDistanceSq;
			}
		}
		if ( rNearest != MAX_ACTORS )
			uiWantedMask |= BITFLAG( rNearest );
	}

	TUINT uiResidentMask = 0;
	for ( Resident& rResident : m_aResidents )
	{
		if ( rResident.uiActor == MAX_ACTORS )
			continue;
		const TUINT uiBit = BITFLAG( rResident.uiActor );
		if ( ( uiWantedMask & uiBit ) == 0 )
		{
			rResident.oAnimal.Unload();
			rResident.oShadow = {};
			rResident.uiActor = MAX_ACTORS;
		}
		else
			uiResidentMask |= uiBit;
	}

	TBOOL bResult = TTRUE;
	for ( TUINT uiActor : auiNearest )
	{
		if ( uiActor == MAX_ACTORS || ( uiResidentMask & BITFLAG( uiActor ) ) != 0 )
			continue;
		const Actor& rActor = m_aActors[ uiActor ];
		TVector4 vPlacement( rActor.vPosition );
		if ( rActor.uiSnapToGround )
		{
			const TFLOAT fOrigin = vPlacement.y - 1.5f;
			TFLOAT fDistance = 6.0f;
			if ( !a_rTerrain.CollideVertical( vPlacement.x, vPlacement.z, fOrigin, TTRUE, fDistance ) )
				continue;
			vPlacement.y = fOrigin + fDistance;
		}
		for ( Resident& rResident : m_aResidents )
		{
			if ( rResident.uiActor != MAX_ACTORS )
				continue;
			TCHAR szRoot[ 56 ];
			TStringManager::String8Format( szRoot, sizeof( szRoot ), "local:Data/Units/FarmAnimals/%s", rActor.szName );
			const TVector4 vFacing( rActor.fFacingX, 0.0f, rActor.fFacingZ, 1.0f );
			if ( rResident.oAnimal.LoadModel( szRoot, vPlacement, vFacing ) )
				rResident.uiActor = uiActor;
			else
			{
				m_uiRejected |= BITFLAG( uiActor );
				bResult = TFALSE;
				TStringManager::String8Copy( m_szFailedPath, rResident.oAnimal.GetFailedPath(), sizeof( m_szFailedPath ) );
			}
			break;
		}
	}

	for ( Resident& rResident : m_aResidents )
	{
		if ( rResident.uiActor == MAX_ACTORS )
			continue;
		if ( !rResident.oAnimal.Update( a_fDeltaTime, a_rPosition ) )
		{
			TStringManager::String8Copy( m_szFailedPath, "otis-ambient-animal-pose", sizeof( m_szFailedPath ) );
			bResult = TFALSE;
		}
		if ( rResident.oAnimal.IsNearby() )
			a_rShadows.Update( rResident.oShadow, rResident.oAnimal.GetPosition(), rResident.oAnimal.GetFacing(), a_rTerrain );
	}
	return bResult;
}

TUINT AOtisPestSquirt_PSP::Render( TRenderInterface_PSP& a_rRenderer, const TRenderCamera_PSP& a_rCamera,
                                 const AShadowManager_PSP& a_rShadows ) const
{
	TUINT uiDraws = 0;
	for ( const Resident& rResident : m_aResidents )
	{
		if ( !rResident.oAnimal.IsNearby() )
			continue;
		a_rShadows.Render( rResident.oShadow, a_rRenderer, a_rCamera );
		TUINT uiLightMaps = 0;
		uiDraws += rResident.oAnimal.Render( a_rRenderer, a_rCamera, uiLightMaps );
	}
	return uiDraws;
}
