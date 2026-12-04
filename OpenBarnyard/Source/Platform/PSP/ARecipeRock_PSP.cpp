#include "pch.h"
#include "ARecipeRock_PSP.h"

#include "GUI/AGUI2.h"
#include "Locale/ALocale.h"
#include "Locale/ALocaleManager.h"

#include <File/TFile.h>
#include <GUI/T2GUIFontManager.h>
#include <Math/TMathInline.h>
#include <Platform/PSP/TModelFactory_PSP.h>
#include <Platform/PSP/TTextureFactory_PSP.h>
#include <Toshi/TString16.h>
#include <Toshi/TStringManager.h>

TOSHI_NAMESPACE_USING

static constexpr TCHAR s_szRecipeRockConfig_PSP[] = "local:Data/Quests/RecipeRocks/rocks.psrr";
static constexpr TCHAR s_szRecipeRockModel_PSP[] = "local:Data/Quests/RecipeRocks/rock.pmes";
static constexpr TCHAR s_szRecipeRockTexture_PSP[] = "local:Data/Quests/RecipeRocks/rock.ptex";
static constexpr TCHAR s_szRecipePageTexture_PSP[] = "local:Data/Quests/RecipeRocks/page.ptex";
static constexpr TFLOAT s_fRecipePageSize_PSP = 0.85f * 0.75f;

const TCHAR* ARecipeRock_PSP::GetDataPath()
{
	return s_szRecipeRockConfig_PSP;
}

TBOOL ARecipeRock_PSP::Load()
{
	Unload();
	TFile* pFile = TFile::Create( GetDataPath(), TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TTRUE;

	static_assert( sizeof( Data ) == 44 );
	static_assert( sizeof( Placement ) == 68 );
	TUINT32 aHeader[ 2 ];
	Data oData;
	const TBOOL bRead = pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	                    aHeader[ 0 ] == 0x52525350 && aHeader[ 1 ] == 1 &&
	                    pFile->Read( &oData, sizeof( oData ) ) == sizeof( oData ) &&
	                    oData.uiRocks > 0 && oData.uiRocks <= MAX_ROCKS &&
	                    pFile->GetSize() == sizeof( aHeader ) + sizeof( oData ) + oData.uiRocks * sizeof( Placement ) &&
	                    pFile->Read( m_aPlacements, oData.uiRocks * sizeof( Placement ) ) == oData.uiRocks * sizeof( Placement );
	pFile->Destroy();
	if ( !bRead || !( oData.fRadius > 0.0f && oData.fRadius < 2.0f ) || oData.uiRecipes == 0 || oData.uiRecipes > 64 ||
	     oData.uiFoundReply == 0 || oData.uiMissingReply == 0 || oData.uiFoundReply == oData.uiMissingReply || oData.uiQuestElement != 1 )
		return TFALSE;
	const TUINT uiMessages = ALocaleManager::Interface()->GetNumStrings();
	if ( uiMessages <= 1780 )
		return TFALSE;
	const TUINT32 aMessages[] = { oData.uiSpeakerMessage, oData.uiRecipeMessage, oData.auiIngredientMessages[ 0 ],
	                              oData.auiIngredientMessages[ 1 ], oData.auiIngredientMessages[ 2 ] };
	for ( TUINT32 uiMessage : aMessages )
		if ( uiMessage == 0 || uiMessage >= uiMessages )
			return TFALSE;

	for ( TUINT i = 0; i < oData.uiRocks; i++ )
	{
		Placement& rPlacement = m_aPlacements[ i ];
		const TMatrix44& rWorld = rPlacement.oWorld;
		if ( !TMath::IsFinite( rWorld.GetTranslation().MagnitudeSq() ) ||
		     !TMath::IsFinite( rWorld.AsBasisVector4( BASISVECTOR_RIGHT ).MagnitudeSq() ) ||
		     !TMath::IsFinite( rWorld.AsBasisVector4( BASISVECTOR_UP ).MagnitudeSq() ) ||
		     !TMath::IsFinite( rWorld.AsBasisVector4( BASISVECTOR_FORWARD ).MagnitudeSq() ) ||
		     !TMath::IsFinite( rPlacement.fScale ) || rPlacement.fScale <= 0.0f )
			return TFALSE;
		rPlacement.oWorld.Scale( rPlacement.fScale );
	}
	const TModelFactory_PSP oModelFactory;
	const TTextureFactory_PSP oTextureFactory;
	if ( !oModelFactory.CreateModelFromFile( m_Model, s_szRecipeRockModel_PSP ) ||
	     !oTextureFactory.CreateTextureFromFile( m_RockTexture, s_szRecipeRockTexture_PSP ) )
	{
		Unload();
		return TFALSE;
	}
	m_Data = oData;
	return TTRUE;
}

void ARecipeRock_PSP::Unload()
{
	ClosePage();
	m_Model.Unload();
	m_RockTexture.Unload();
	m_Data = {};
	m_iCollectedRock = -1;
	m_bAcknowledged = TFALSE;
}

TBOOL ARecipeRock_PSP::Collect( const TVector4& a_rPosition )
{
	if ( HasRecipe() )
		return TFALSE;

	TINT iClosest = -1;
	TFLOAT fDistanceSq = m_Data.fRadius * m_Data.fRadius;
	for ( TUINT i = 0; i < m_Data.uiRocks; i++ )
	{
		const TFLOAT fRockDistanceSq = TVector4::DistanceSq( a_rPosition, m_aPlacements[ i ].oWorld.GetTranslation() );
		if ( fRockDistanceSq < fDistanceSq )
		{
			fDistanceSq = fRockDistanceSq;
			iClosest = i;
		}
	}
	if ( iClosest < 0 || !OpenPage() )
		return TFALSE;
	m_iCollectedRock = iClosest;
	return TTRUE;
}

static void AAddRecipeLabel_PSP( AGUI2TextBox& a_rLabel, T2GUIFont* a_pFont, const TWCHAR* a_wszText, TFLOAT a_fY, TUINT32 a_uiColour )
{
	T2GUIElement* pRoot = AGUI2::GetRootElement();
	a_rLabel.Create( a_pFont, pRoot->GetWidth() * s_fRecipePageSize_PSP * 0.9f );
	a_rLabel.SetText( a_wszText );
	a_rLabel.SetTextAlign( T2GUIFont::TextAlign_Center );
	a_rLabel.SetAttachment( T2GUIATTACHMENT_TOPCENTER, T2GUIATTACHMENT_TOPCENTER );
	a_rLabel.SetTranslation( 0.0f, pRoot->GetHeight() * a_fY );
	a_rLabel.SetColour( a_uiColour );
	pRoot->AddChildTail( a_rLabel );
}

TBOOL ARecipeRock_PSP::OpenPage()
{
	T2GUIFont* pFont18 = T2GUIFontManager::FindFont( "Rekord18" );
	T2GUIFont* pFont26 = T2GUIFontManager::FindFont( "Rekord26" );
	const TTextureFactory_PSP oFactory;
	if ( pFont18 == TNULL || pFont26 == TNULL || !oFactory.CreateTextureFromFile( m_PageTexture, s_szRecipePageTexture_PSP ) )
		return TFALSE;

	auto* pLocale = ALocaleManager::Interface();
	const TWCHAR* wszPageLabel = pLocale->GetString( 1780 );
	const TWCHAR* wszFirst = pLocale->GetString( m_Data.auiIngredientMessages[ 0 ] );
	const TWCHAR* wszSecond = pLocale->GetString( m_Data.auiIngredientMessages[ 1 ] );
	const TWCHAR* wszThird = pLocale->GetString( m_Data.auiIngredientMessages[ 2 ] );
	TCHAR szCount[ 16 ];
	TWCHAR wszCount[ 16 ];
	TStringManager::String8Format( szCount, TARRAYSIZE( szCount ), " 1/%u", m_Data.uiRecipes );
	TStringManager::StringCharToUnicode( wszCount, szCount, -1 );
	TString16 strPageNumber( wszPageLabel );
	strPageNumber.Concat( wszCount, -1 );
	TStringManager::String16CopySafe( m_wszPageNumber, strPageNumber.GetString(), TARRAYSIZE( m_wszPageNumber ) );
	TString16 strIngredients( wszFirst );
	strIngredients.Concat( L" + ", 3 );
	strIngredients.Concat( wszSecond, -1 );
	strIngredients.Concat( L" + ", 3 );
	strIngredients.Concat( wszThird, -1 );
	TStringManager::String16CopySafe( m_wszIngredients, strIngredients.GetString(), TARRAYSIZE( m_wszIngredients ) );
	ALocale::FormatInputTags( m_wszPrompt, TARRAYSIZE( m_wszPrompt ), 1776 );
	AAddRecipeLabel_PSP( m_PageNumber, pFont26, m_wszPageNumber, 0.22f, 0xffffffdd );
	AAddRecipeLabel_PSP( m_RecipeName, pFont26, pLocale->GetString( m_Data.uiRecipeMessage ), 0.32f, 0xffffffff );
	AAddRecipeLabel_PSP( m_Ingredients, pFont18, m_wszIngredients, 0.69f, 0xffffffdd );
	AAddRecipeLabel_PSP( m_Prompt, pFont18, m_wszPrompt, 0.88f, 0xffffffff );
	m_bPageOpen = TTRUE;
	return TTRUE;
}

void ARecipeRock_PSP::ClosePage()
{
	if ( !m_bPageOpen )
		return;
	m_Prompt.RemoveSelf();
	m_Ingredients.RemoveSelf();
	m_RecipeName.RemoveSelf();
	m_PageNumber.RemoveSelf();
	m_PageTexture.Unload();
	m_bPageOpen = TFALSE;
}

TUINT ARecipeRock_PSP::Render( TRenderInterface_PSP& a_rRenderer, const TRenderCamera_PSP& a_rCamera ) const
{
	if ( m_Data.uiRocks == 0 )
		return 0;

	static const TRenderMaterial_PSP s_Material = {
		TTRUE, TRENDERTEXTUREFUNCTION_PSP_MODULATE, TRENDERCULLMODE_PSP_NONE, TRENDERALPHAMODE_PSP_OPAQUE,
		TRENDERTEXTUREADDRESS_PSP_WRAP, TRENDERTEXTUREADDRESS_PSP_WRAP,
	};
	const TVector4 vCamera( a_rCamera.aPosition[ 0 ], a_rCamera.aPosition[ 1 ], a_rCamera.aPosition[ 2 ], 1.0f );
	static constexpr TFLOAT fRenderDistanceSq = 60.0f * 60.0f; // ARegrowthManager::m_fRenderDistance.
	a_rRenderer.BeginWorldModelBatch( a_rCamera );
	TUINT uiDraws = 0;
	for ( TUINT i = 0; i < m_Data.uiRocks; i++ )
	{
		const TMatrix44& rWorld = m_aPlacements[ i ].oWorld;
		if ( TINT( i ) == m_iCollectedRock || TVector4::DistanceSq( vCamera, rWorld.GetTranslation() ) >= fRenderDistanceSq )
			continue;
		a_rRenderer.DrawWorldModel( m_Model, rWorld, s_Material, &m_RockTexture );
		uiDraws++;
	}
	return uiDraws;
}

void ARecipeRock_PSP::RenderPage( TRenderInterface_PSP& a_rRenderer ) const
{
	if ( !m_bPageOpen )
		return;
	static constexpr TFLOAT fWidth = TRenderInterface_PSP::SCREEN_WIDTH;
	static constexpr TFLOAT fHeight = TRenderInterface_PSP::SCREEN_HEIGHT;
	a_rRenderer.DrawColourRectangle( 0.0f, 0.0f, fWidth, fHeight, 0x7f000000 );
	a_rRenderer.DrawTextureSprite( m_PageTexture, fWidth * ( 1.0f - s_fRecipePageSize_PSP ) * 0.5f,
	                               fHeight * ( 1.0f - s_fRecipePageSize_PSP ) * 0.5f,
	                               fWidth * s_fRecipePageSize_PSP, fHeight * s_fRecipePageSize_PSP );
}

TUINT ARecipeRock_PSP::GetReply() const
{
	if ( m_bAcknowledged )
		return 0;
	return HasRecipe() ? m_Data.uiFoundReply : m_Data.uiMissingReply;
}

void ARecipeRock_PSP::AcknowledgeRecipe()
{
	if ( HasRecipe() )
		m_bAcknowledged = TTRUE;
}
