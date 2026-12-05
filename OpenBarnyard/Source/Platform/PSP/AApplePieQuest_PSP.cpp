#include "pch.h"
#include "AApplePieQuest_PSP.h"

#include "ASimPlayer_PSP.h"
#include "ASpeechSeqActivity_PSP.h"
#include "ATerrainCollision_PSP.h"
#include "GUI/AGUI2.h"
#include "Locale/ALocaleManager.h"

#include <File/TFile.h>
#include <GUI/T2GUIFontManager.h>
#include <Math/TMathInline.h>
#include <Toshi/TString16.h>
#include <Toshi/TStringManager.h>

#include <cstdlib>

TOSHI_NAMESPACE_USING

static constexpr TCHAR s_szApplePieData_PSP[] = "local:Data/Quests/ApplePieIngredients/gameplay.papi";
static constexpr TCHAR s_szKitchenTerrain_PSP[] = "local:Data/Terrain/Kitchen";
static const TRenderMaterial_PSP s_IngredientMaterial_PSP = {
	TTRUE, TRENDERTEXTUREFUNCTION_PSP_MODULATE, TRENDERCULLMODE_PSP_NONE, TRENDERALPHAMODE_PSP_OPAQUE,
	TRENDERTEXTUREADDRESS_PSP_WRAP, TRENDERTEXTUREADDRESS_PSP_WRAP,
};
static constexpr TUINT s_auiIngredientNames_PSP[] = { 369, 408 };

const TCHAR* AApplePieQuest_PSP::GetDataPath()
{
	return s_szApplePieData_PSP;
}

TBOOL AApplePieQuest_PSP::Load()
{
	Unload();
	TFile* pFile = TFile::Create( GetDataPath(), TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TTRUE;

	static_assert( sizeof( Data ) == 84 );
	static_assert( sizeof( Sack ) == 72 );
	static_assert( sizeof( TVector3 ) == 12 && sizeof( TVector2 ) == 8 );
	TUINT32 aHeader[ 2 ];
	Data oData;
	TBOOL bRead = pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	              aHeader[ 0 ] == 0x49504150 && aHeader[ 1 ] == 1 &&
	              pFile->Read( &oData, sizeof( oData ) ) == sizeof( oData ) &&
	              oData.uiTrees > 0 && oData.uiTrees <= MAX_TREES &&
	              oData.uiSacks > 0 && oData.uiSacks <= MAX_SACKS &&
	              oData.uiEntryPoints >= 3 && oData.uiEntryPoints <= MAX_ENTRY_POINTS &&
	              oData.uiFruitPerTree > 0 && oData.uiFruitPerTree <= MAX_FRUIT_SLOTS &&
	              oData.uiRecipeApples > 0 && oData.uiRecipeApples < PAN_SIZE &&
	              oData.uiRecipeFlour == PAN_SIZE - oData.uiRecipeApples;
	for ( TUINT i = 0; bRead && i < oData.uiTrees; i++ )
	{
		Tree& rTree = m_aTrees[ i ];
		bRead = pFile->Read( &rTree.vPosition, sizeof( rTree.vPosition ) ) == sizeof( rTree.vPosition ) &&
		        pFile->Read( &rTree.uiSlots, sizeof( rTree.uiSlots ) ) == sizeof( rTree.uiSlots ) &&
		        rTree.uiSlots >= oData.uiFruitPerTree && rTree.uiSlots <= MAX_FRUIT_SLOTS &&
		        pFile->Read( rTree.avSlots, rTree.uiSlots * sizeof( TVector3 ) ) == rTree.uiSlots * sizeof( TVector3 );
	}
	bRead = bRead &&
	        pFile->Read( m_aSacks, oData.uiSacks * sizeof( Sack ) ) == oData.uiSacks * sizeof( Sack ) &&
	        pFile->Read( m_avEntryPoints, oData.uiEntryPoints * sizeof( TVector2 ) ) == oData.uiEntryPoints * sizeof( TVector2 ) &&
	        pFile->Tell() == pFile->GetSize();
	pFile->Destroy();
	if ( !bRead )
		return TFALSE;

	for ( TFLOAT fValue : oData.afCamera )
		if ( !TMath::IsFinite( fValue ) )
			return TFALSE;
	for ( TUINT i = 0; i < oData.uiSacks; i++ )
		if ( !( m_aSacks[ i ].fFlourChance >= 0.0f && m_aSacks[ i ].fFlourChance <= 1.0f ) )
			return TFALSE;

	const TModelFactory_PSP oModelFactory;
	const TTextureFactory_PSP oTextureFactory;
	static constexpr const TCHAR* s_apNames[] = { "apple", "flour", "flour-sack", "apple-pie" };
	for ( TUINT i = 0; i < NUM_MODELS; i++ )
	{
		TCHAR szPath[ 72 ];
		TStringManager::String8Format( szPath, TARRAYSIZE( szPath ), "local:Data/Quests/ApplePieIngredients/%s.pmes", s_apNames[ i ] );
		if ( !oModelFactory.CreateModelFromFile( m_aModels[ i ], szPath ) )
		{
			Unload();
			return TFALSE;
		}
		TStringManager::String8Format( szPath, TARRAYSIZE( szPath ), "local:Data/Quests/ApplePieIngredients/%s.ptex", s_apNames[ i ] );
		if ( !oTextureFactory.CreateTextureFromFile( m_aTextures[ i ], szPath ) )
		{
			Unload();
			return TFALSE;
		}
	}
	m_Data = oData;
	m_KitchenCamera = {
		{ oData.afCamera[ 0 ], oData.afCamera[ 1 ], oData.afCamera[ 2 ] },
		{ oData.afCamera[ 3 ], oData.afCamera[ 4 ], oData.afCamera[ 5 ] },
		{ oData.afCamera[ 6 ], oData.afCamera[ 7 ], oData.afCamera[ 8 ] },
		40.0f,
		0.2f,
	};
	return TTRUE;
}

void AApplePieQuest_PSP::Unload()
{
	CloseKitchen();
	for ( TUINT i = 0; i < NUM_MODELS; i++ )
	{
		m_aModels[ i ].Unload();
		m_aTextures[ i ].Unload();
	}
	for ( Pickup& rPickup : m_aPickups )
		rPickup.fLife = 0.0f;
	for ( Tree& rTree : m_aTrees )
		rTree.fRegrowTime = 0.0f;
	m_Data = {};
	m_auiInventory[ ITEM_APPLE ] = m_auiInventory[ ITEM_FLOUR ] = 0;
	m_uiOpenedSacks = m_uiCoins = m_uiPies = m_uiElement = 0;
	m_iKickedTree = -1;
	m_bDeliveredPie = m_bAtKitchenEntrance = TFALSE;
}

TUINT AApplePieQuest_PSP::SelectReply() const
{
	switch ( m_uiElement )
	{
		case 0:
			if ( GetApples() >= m_Data.uiRecipeApples )
				return m_Data.auiReplies[ APPLES_COLLECTED ];
			return GetApples() == 0 ? m_Data.auiReplies[ APPLES_MISSING ] : 0;
		case APPLES:
			if ( GetFlour() >= m_Data.uiRecipeFlour )
				return m_Data.auiReplies[ FLOUR_COLLECTED ];
			return GetFlour() == 0 ? m_Data.auiReplies[ FLOUR_MISSING ] : 0;
		case FLOUR:
			return m_Data.auiReplies[ m_uiPies > 0 ? PIE_DELIVERED : PIE_MISSING ];
		default:
			return 0;
	}
}

TBOOL AApplePieQuest_PSP::UpdateReply( TUINT a_uiReply, TUINT a_uiPoint )
{
	if ( !a_uiReply )
		return TFALSE;
	if ( a_uiPoint == ASpeechSeqActivity_PSP::QUEST_POINT_EXIT_IN )
	{
		if ( a_uiReply == m_Data.auiReplies[ APPLES_COLLECTED ] )
			m_uiElement = APPLES;
		else if ( a_uiReply == m_Data.auiReplies[ FLOUR_COLLECTED ] )
			m_uiElement = FLOUR;
	}
	if ( a_uiReply == m_Data.auiReplies[ PIE_DELIVERED ] )
	{
		if ( a_uiPoint == ASpeechSeqActivity_PSP::QUEST_POINT_ENTER_IN && !m_bDeliveredPie && m_uiPies > 0 )
		{
			m_uiPies--;
			m_bDeliveredPie = TTRUE;
		}
		if ( a_uiPoint == ASpeechSeqActivity_PSP::QUEST_POINT_COMPLETE && m_bDeliveredPie && m_uiElement != PIE )
		{
			m_uiElement = PIE;
			return TTRUE;
		}
	}
	return TFALSE;
}

static TFLOAT AIngredientGround_PSP( const ATerrainCollision_PSP& a_rTerrain, const TVector3& a_rPosition, TFLOAT a_fFallback )
{
	const TFLOAT fOrigin = a_rPosition.y - 0.5f;
	TFLOAT fDistance;
	return a_rTerrain.CollideVertical( a_rPosition.x, a_rPosition.z, fOrigin, TTRUE, fDistance ) ?
	       fOrigin + fDistance : a_fFallback;
}

void AApplePieQuest_PSP::SpawnPickup( Item a_eItem, const TVector3& a_rPosition, TFLOAT a_fGround, TFLOAT a_fLife )
{
	for ( Pickup& rPickup : m_aPickups )
	{
		if ( rPickup.fLife > 0.0f )
			continue;
		rPickup = { a_rPosition, a_fGround, 0.0f, a_fLife, a_eItem };
		return;
	}
}

void AApplePieQuest_PSP::SpawnFruit( Tree& a_rTree, const ATerrainCollision_PSP& a_rTerrain )
{
	for ( TUINT i = 0; i < m_Data.uiFruitPerTree; i++ )
	{
		const TVector3& rFruit = a_rTree.avSlots[ i ];
		const TFLOAT fGround = AIngredientGround_PSP( a_rTerrain, rFruit, a_rTree.vPosition.y );
		const TFLOAT fLife = 15.0f + TFLOAT( std::rand() % 6 );
		SpawnPickup( ITEM_APPLE, rFruit, fGround - 0.08f, fLife );
	}
	a_rTree.fRegrowTime = 10.0f;
}

void AApplePieQuest_PSP::Update( TFLOAT a_fDeltaTime, const ATerrainCollision_PSP& a_rTerrain )
{
	if ( IsCooking() )
	{
		if ( m_eCooking == COOKING_IN_PROGRESS && ( m_fCookingTime -= a_fDeltaTime ) <= 0.0f )
		{
			if ( m_bCorrectRecipe )
				m_uiPies++;
			m_eCooking = COOKING_RESULT;
			UpdateKitchenLabels();
		}
		return;
	}
	if ( !m_Data.uiTrees )
		return;

	for ( TUINT i = 0; i < m_Data.uiTrees; i++ )
		m_aTrees[ i ].fRegrowTime = TMath::Max( 0.0f, m_aTrees[ i ].fRegrowTime - a_fDeltaTime );
	if ( m_iKickedTree >= 0 && ( m_fKickTime -= a_fDeltaTime ) <= 0.0f )
	{
		SpawnFruit( m_aTrees[ m_iKickedTree ], a_rTerrain );
		m_iKickedTree = -1;
	}
	for ( Pickup& rPickup : m_aPickups )
	{
		if ( rPickup.fLife <= 0.0f )
			continue;
		rPickup.fLife -= a_fDeltaTime;
		if ( rPickup.vPosition.y < rPickup.fGround )
		{
			rPickup.fVerticalSpeed += 9.81f * a_fDeltaTime;
			rPickup.vPosition.y = TMath::Min( rPickup.fGround, rPickup.vPosition.y + rPickup.fVerticalSpeed * a_fDeltaTime );
		}
	}
}

static TFLOAT AIngredientReach_PSP( const ASimPlayer_PSP& a_rPlayer, const TVector3& a_rPosition,
                                   TFLOAT a_fDistance, TFLOAT a_fMinDot )
{
	const TVector4& rPlayer = a_rPlayer.GetPosition();
	const TVector4& rFacing = a_rPlayer.GetFacing();
	const TFLOAT fX = a_rPosition.x - rPlayer.x;
	const TFLOAT fZ = a_rPosition.z - rPlayer.z;
	const TFLOAT fDistanceSq = fX * fX + fZ * fZ;
	if ( fDistanceSq >= a_fDistance * a_fDistance || TMath::Abs( a_rPosition.y - rPlayer.y ) > 1.65f ||
	     ( fDistanceSq > 0.0001f && rFacing.x * fX + rFacing.z * fZ < a_fMinDot * TMath::Sqrt( fDistanceSq ) ) )
		return a_fDistance * a_fDistance;
	return fDistanceSq;
}

TBOOL AApplePieQuest_PSP::Interact( ASimPlayer_PSP& a_rPlayer, const ATerrainCollision_PSP& a_rTerrain, TBOOL a_bKitchenUnlocked )
{
	if ( !m_Data.uiTrees || a_rPlayer.HasAction() )
		return TFALSE;
	if ( a_bKitchenUnlocked && IsKitchenEntrance( a_rPlayer.GetPosition() ) )
		return OpenKitchen();

	Pickup* pClosestPickup = TNULL;
	TFLOAT fClosest = 1.1f * 1.1f;
	for ( Pickup& rPickup : m_aPickups )
	{
		if ( rPickup.fLife <= 0.0f || rPickup.vPosition.y < rPickup.fGround )
			continue;
		const TFLOAT fDistance = AIngredientReach_PSP( a_rPlayer, rPickup.vPosition, 1.1f, 0.0f );
		if ( fDistance < fClosest )
		{
			pClosestPickup = &rPickup;
			fClosest = fDistance;
		}
	}
	if ( pClosestPickup != TNULL && a_rPlayer.StartAction( ASimPlayer_PSP::ACTION_PICKUP ) )
	{
		m_auiInventory[ pClosestPickup->eItem ]++;
		pClosestPickup->fLife = 0.0f;
		return TTRUE;
	}

	TINT iClosestSack = -1;
	fClosest = 0.9f * 0.9f;
	for ( TUINT i = 0; i < m_Data.uiSacks; i++ )
	{
		if ( m_uiOpenedSacks & BITFLAG( i ) )
			continue;
		const TFLOAT fDistance = AIngredientReach_PSP( a_rPlayer, m_aSacks[ i ].oWorld.GetTranslation().AsVector3(), 0.9f, 0.0f );
		if ( fDistance < fClosest )
		{
			iClosestSack = i;
			fClosest = fDistance;
		}
	}
	if ( iClosestSack >= 0 && a_rPlayer.StartAction( ASimPlayer_PSP::ACTION_KICK ) )
	{
		const Sack& rSack = m_aSacks[ iClosestSack ];
		m_uiOpenedSacks |= BITFLAG( iClosestSack );
		const TFLOAT fRoll = TFLOAT( std::rand() % 10000 ) / 10000.0f;
		if ( fRoll < rSack.fFlourChance )
		{
			TVector3 vPosition = rSack.oWorld.GetTranslation().AsVector3();
			vPosition.y -= 0.35f;
			const TFLOAT fGround = AIngredientGround_PSP( a_rTerrain, vPosition, vPosition.y + 0.35f );
			SpawnPickup( ITEM_FLOUR, vPosition, fGround - 0.08f, 120.0f );
		}
		else
			m_uiCoins += rSack.uiCoins;
		return TTRUE;
	}

	TINT iClosestTree = -1;
	fClosest = 2.5f * 2.5f;
	for ( TUINT i = 0; i < m_Data.uiTrees; i++ )
	{
		const Tree& rTree = m_aTrees[ i ];
		if ( rTree.fRegrowTime > 0.0f )
			continue;
		const TFLOAT fDistance = AIngredientReach_PSP( a_rPlayer, rTree.vPosition, 2.5f, 0.8f );
		if ( fDistance < fClosest )
		{
			iClosestTree = i;
			fClosest = fDistance;
		}
	}
	if ( iClosestTree < 0 || !a_rPlayer.StartAction( ASimPlayer_PSP::ACTION_KICK ) )
		return TFALSE;
	m_iKickedTree = iClosestTree;
	m_fKickTime = 0.26f;
	return TTRUE;
}

TBOOL AApplePieQuest_PSP::IsKitchenEntrance( const TVector4& a_rPosition ) const
{
	TBOOL bInside = TFALSE;
	for ( TUINT i = 0, j = m_Data.uiEntryPoints; i < m_Data.uiEntryPoints; i++ )
	{
		const TVector2& rA = m_avEntryPoints[ i ];
		const TVector2& rB = m_avEntryPoints[ j - 1 ];
		if ( ( rA.y > a_rPosition.z ) != ( rB.y > a_rPosition.z ) &&
		     a_rPosition.x < rA.x + ( a_rPosition.z - rA.y ) * ( rB.x - rA.x ) / ( rB.y - rA.y ) )
			bInside = !bInside;
		j = i + 1;
	}
	return bInside;
}

TBOOL AApplePieQuest_PSP::CheckKitchenEntrance( const TVector4& a_rPosition, TBOOL a_bUnlocked )
{
	const TBOOL bInside = IsKitchenEntrance( a_rPosition );
	const TBOOL bEntered = bInside && !m_bAtKitchenEntrance;
	m_bAtKitchenEntrance = bInside;
	return bEntered && a_bUnlocked && OpenKitchen();
}

TBOOL AApplePieQuest_PSP::OpenKitchen()
{
	T2GUIFont* pFont = T2GUIFontManager::FindFont( "Rekord18" );
	if ( pFont == TNULL || !m_Kitchen.Load( s_szKitchenTerrain_PSP ) )
		return TFALSE;
	T2GUIElement* pRoot = AGUI2::GetRootElement();
	for ( TUINT i = 0; i < TARRAYSIZE( m_aKitchenLabels ); i++ )
	{
		AGUI2TextBox& rLabel = m_aKitchenLabels[ i ];
		rLabel.Create( pFont, pRoot->GetWidth() * 0.94f );
		rLabel.SetTextAlign( T2GUIFont::TextAlign_Center );
		rLabel.SetAttachment( T2GUIATTACHMENT_TOPCENTER, T2GUIATTACHMENT_TOPCENTER );
		rLabel.SetTranslation( 0.0f, pRoot->GetHeight() * ( 0.67f + 0.1f * i ) );
		rLabel.SetColour( 0xffffffff );
		pRoot->AddChildTail( rLabel );
	}
	m_uiPanCount = 0;
	m_uiSelectedIngredient = GetApples() != 0 ? ITEM_APPLE : ITEM_FLOUR;
	m_eCooking = COOKING_CHOOSING;
	UpdateKitchenLabels();
	return TTRUE;
}

void AApplePieQuest_PSP::CloseKitchen()
{
	if ( IsCooking() )
		for ( AGUI2TextBox& rLabel : m_aKitchenLabels )
			rLabel.RemoveSelf();
	m_eCooking = COOKING_CLOSED;
	m_Kitchen.Unload();
}

void AApplePieQuest_PSP::UpdateKitchenLabels()
{
	auto* pLocale = ALocaleManager::Interface();
	m_wszIngredient[ 0 ] = m_wszPan[ 0 ] = m_wszPrompt[ 0 ] = 0;
	if ( m_eCooking == COOKING_CHOOSING )
	{
		TCHAR szCount[ 16 ];
		TWCHAR wszCount[ 16 ];
		TStringManager::String8Format( szCount, TARRAYSIZE( szCount ), " (%u)", m_auiInventory[ m_uiSelectedIngredient ] );
		TStringManager::StringCharToUnicode( wszCount, szCount, -1 );
		TString16 strIngredient( pLocale->GetString( s_auiIngredientNames_PSP[ m_uiSelectedIngredient ] ) );
		strIngredient.Concat( wszCount, -1 );
		TStringManager::String16CopySafe( m_wszIngredient, strIngredient.GetString(), TARRAYSIZE( m_wszIngredient ) );

		TString16 strPan;
		for ( TUINT i = 0; i < m_uiPanCount; i++ )
		{
			if ( i > 0 )
				strPan.Concat( L" + ", 3 );
			strPan.Concat( pLocale->GetString( s_auiIngredientNames_PSP[ m_aPan[ i ] ] ), -1 );
		}
		if ( m_uiPanCount > 0 )
			TStringManager::String16CopySafe( m_wszPan, strPan.GetString(), TARRAYSIZE( m_wszPan ) );

		TString16 strPrompt( pLocale->GetString( m_uiPanCount == PAN_SIZE ? 857 : 855 ) );
		strPrompt.Concat( L"    ", 4 );
		strPrompt.Concat( pLocale->GetString( m_uiPanCount > 0 ? 856 : 858 ), -1 );
		TStringManager::String16CopySafe( m_wszPrompt, strPrompt.GetString(), TARRAYSIZE( m_wszPrompt ) );
	}
	else if ( m_eCooking == COOKING_IN_PROGRESS )
		TStringManager::String16CopySafe( m_wszIngredient, pLocale->GetString( 857 ), TARRAYSIZE( m_wszIngredient ) );
	else
	{
		TStringManager::String16CopySafe( m_wszIngredient, pLocale->GetString( m_bCorrectRecipe ? 869 : 276 ), TARRAYSIZE( m_wszIngredient ) );
		TStringManager::String16CopySafe( m_wszPrompt, pLocale->GetString( 858 ), TARRAYSIZE( m_wszPrompt ) );
	}
	m_aKitchenLabels[ 0 ].SetText( m_wszIngredient );
	m_aKitchenLabels[ 1 ].SetText( m_wszPan );
	m_aKitchenLabels[ 2 ].SetText( m_wszPrompt );
}

void AApplePieQuest_PSP::ProcessCookingCommand( AInputCommand a_eCommand )
{
	const TBOOL bConfirm = a_eCommand == AInputCommand_Shoot || a_eCommand == AInputCommand_OK ||
	                       a_eCommand == AInputCommand_Interact;
	if ( m_eCooking == COOKING_RESULT )
	{
		if ( bConfirm || a_eCommand == AInputCommand_Cancel )
			CloseKitchen();
		return;
	}
	if ( m_eCooking != COOKING_CHOOSING )
		return;
	if ( a_eCommand == AInputCommand_Cancel )
	{
		if ( m_uiPanCount == 0 )
		{
			CloseKitchen();
			return;
		}
		m_auiInventory[ m_aPan[ --m_uiPanCount ] ]++;
	}
	else if ( a_eCommand == AInputCommand_Left || a_eCommand == AInputCommand_Right )
		m_uiSelectedIngredient = m_uiSelectedIngredient == ITEM_APPLE ? ITEM_FLOUR : ITEM_APPLE;
	else if ( bConfirm )
	{
		if ( m_uiPanCount == PAN_SIZE )
		{
			TUINT uiApples = 0;
			for ( TUINT uiItem : m_aPan )
				uiApples += uiItem == ITEM_APPLE;
			m_bCorrectRecipe = uiApples == m_Data.uiRecipeApples && PAN_SIZE - uiApples == m_Data.uiRecipeFlour;
			m_fCookingTime = 5.0f;
			m_eCooking = COOKING_IN_PROGRESS;
		}
		else if ( m_auiInventory[ m_uiSelectedIngredient ] != 0 )
		{
			m_auiInventory[ m_uiSelectedIngredient ]--;
			m_aPan[ m_uiPanCount++ ] = m_uiSelectedIngredient;
		}
	}
	else
		return;
	UpdateKitchenLabels();
}

static void ADrawIngredient_PSP( TRenderInterface_PSP& a_rRenderer, const TModel_PSP& a_rModel, const T2Texture& a_rTexture,
                                 const TVector3& a_rPosition )
{
	TMatrix44 oWorld;
	oWorld.Identity();
	oWorld.SetTranslation( TVector4( a_rPosition.x, a_rPosition.y, a_rPosition.z, 1.0f ) );
	a_rRenderer.DrawWorldModel( a_rModel, oWorld, s_IngredientMaterial_PSP, &a_rTexture );
}

void AApplePieQuest_PSP::Render( TRenderInterface_PSP& a_rRenderer, const TRenderCamera_PSP& a_rCamera ) const
{
	if ( IsCooking() )
	{
		a_rRenderer.ClearFog();
		m_Kitchen.Render( a_rRenderer, m_KitchenCamera );
		if ( m_eCooking == COOKING_RESULT && m_bCorrectRecipe )
		{
			a_rRenderer.BeginWorldModelBatch( m_KitchenCamera );
			ADrawIngredient_PSP( a_rRenderer, m_aModels[ ITEM_PIE ], m_aTextures[ ITEM_PIE ], TVector3( -0.75f, -10.2f, -14.3f ) );
		}
		return;
	}
	if ( !m_Data.uiTrees )
		return;

	const TVector3 vCamera( a_rCamera.aPosition[ 0 ], a_rCamera.aPosition[ 1 ], a_rCamera.aPosition[ 2 ] );
	a_rRenderer.BeginWorldModelBatch( a_rCamera );
	for ( TUINT i = 0; i < m_Data.uiSacks; i++ )
	{
		const TMatrix44& rWorld = m_aSacks[ i ].oWorld;
		if ( !( m_uiOpenedSacks & BITFLAG( i ) ) && ( rWorld.GetTranslation().AsVector3() - vCamera ).MagnitudeSq() < 30.0f * 30.0f )
			a_rRenderer.DrawWorldModel( m_aModels[ ITEM_SACK ], rWorld, s_IngredientMaterial_PSP, &m_aTextures[ ITEM_SACK ] );
	}
	for ( TUINT i = 0; i < m_Data.uiTrees; i++ )
	{
		const Tree& rTree = m_aTrees[ i ];
		if ( rTree.fRegrowTime > 0.0f || ( rTree.vPosition - vCamera ).MagnitudeSq() >= 16.0f * 16.0f )
			continue;
		for ( TUINT j = 0; j < m_Data.uiFruitPerTree; j++ )
			ADrawIngredient_PSP( a_rRenderer, m_aModels[ ITEM_APPLE ], m_aTextures[ ITEM_APPLE ], rTree.avSlots[ j ] );
	}
	for ( const Pickup& rPickup : m_aPickups )
	{
		if ( rPickup.fLife > 0.0f && ( rPickup.vPosition - vCamera ).MagnitudeSq() < 20.0f * 20.0f )
			ADrawIngredient_PSP( a_rRenderer, m_aModels[ rPickup.eItem ], m_aTextures[ rPickup.eItem ], rPickup.vPosition );
	}
}
