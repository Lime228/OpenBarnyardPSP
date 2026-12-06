#include "pch.h"
#include "AItemCountHudElement_PSP.h"

#include "GUI/AGUI2.h"

#include <File/TFile.h>
#include <GUI/T2GUIFontManager.h>
#include <GUI/T2GUITextureSectionManager.h>
#include <Platform/PSP/TTextureFactory_PSP.h>
#include <Toshi/TStringManager.h>

TOSHI_NAMESPACE_USING

static constexpr TCHAR s_szCountConfig_PSP[] = "local:Data/Quests/ApplePieIngredients/counter.psih";
static constexpr TCHAR s_szCountBacking_PSP[] = "local:Data/Quests/ApplePieIngredients/count-backing.ptex";
static constexpr const TCHAR* s_aszItemIcons_PSP[] = {
	"local:Data/Quests/ApplePieIngredients/count-rock.ptex",
	"local:Data/Quests/ApplePieIngredients/count-apple.ptex",
	"local:Data/Quests/ApplePieIngredients/count-flour.ptex",
	"local:Data/Quests/OtisPestSquirt/count-squirted.ptex",
};

const TCHAR* AItemCountHudElement_PSP::GetDataPath()
{
	return s_szCountConfig_PSP;
}

TBOOL AItemCountHudElement_PSP::Load()
{
	Unload();
	TFile* pFile = TFile::Create( GetDataPath(), TFILEMODE_READ | TFILEMODE_NOBUFFER );
	if ( pFile == TNULL )
		return TTRUE;

	static_assert( TARRAYSIZE( s_aszItemIcons_PSP ) == NUM_ITEMS );
	static_assert( sizeof( Icon ) == 12 );
	TUINT32 aHeader[ 4 ];
	const TSIZE uiRecipeSizes = SQUIRTED * sizeof( Icon );
	const TBOOL bRead = pFile->GetSize() == sizeof( aHeader ) + uiRecipeSizes &&
	                    pFile->Read( aHeader, sizeof( aHeader ) ) == sizeof( aHeader ) &&
	                    aHeader[ 0 ] == 0x48495350 && aHeader[ 1 ] == 1 &&
	                    pFile->Read( m_aSizes, uiRecipeSizes ) == uiRecipeSizes;
	pFile->Destroy();
	if ( !bRead || aHeader[ 2 ] == 0 || aHeader[ 2 ] > 512 || aHeader[ 3 ] == 0 || aHeader[ 3 ] > 512 )
		return TFALSE;
	for ( TUINT i = 0; i < SQUIRTED; i++ )
	{
		const Icon& rIcon = m_aSizes[ i ];
		if ( rIcon.uiWidth == 0 || rIcon.uiWidth > 512 || rIcon.uiHeight == 0 || rIcon.uiHeight > 512 ||
		     rIcon.uiRequired == 0 || rIcon.uiRequired > 99 )
			return TFALSE;
	}

	const TTextureFactory_PSP oFactory;
	if ( !oFactory.CreateTextureFromFile( m_Backing, s_szCountBacking_PSP ) ||
	     aHeader[ 2 ] > m_Backing.GetWidth() || aHeader[ 3 ] > m_Backing.GetHeight() )
		return TFALSE;
	for ( TUINT i = 0; i < SQUIRTED; i++ )
		if ( !oFactory.CreateTextureFromFile( m_aIcons[ i ], s_aszItemIcons_PSP[ i ] ) ||
		     m_aSizes[ i ].uiWidth > m_aIcons[ i ].GetWidth() || m_aSizes[ i ].uiHeight > m_aIcons[ i ].GetHeight() )
			return TFALSE;

	T2GUIFont* pFont = T2GUIFontManager::FindFont( "Rekord26" );
	if ( pFont == TNULL )
		return TFALSE;
	m_uiBackingWidth = aHeader[ 2 ];
	m_uiBackingHeight = aHeader[ 3 ];
	TFLOAT fPickupHeight = TFLOAT( m_uiBackingHeight );
	if ( auto* pBuck = T2GUITextureSectionManager::GetTextureSection( "BarnYard_Buck" ) )
		fPickupHeight = TMath::Max( fPickupHeight, pBuck->GetHeight() * 0.75f );
	m_fBackingY = fPickupHeight * 1.1f;
	m_Text.Create( pFont, pFont->GetTextWidth( L"99/99", 1.0f ) * 2.0f );
	m_Text.SetAttachment( T2GUIATTACHMENT_TOPRIGHT, T2GUIATTACHMENT_MIDDLERIGHT );
	m_Text.SetTranslation( -20.0f, m_fBackingY + TFLOAT( m_uiBackingHeight ) * 0.5f );
	m_Text.SetTextAlign( T2GUIFont::TextAlign_Left );
	AGUI2::GetRootElement()->AddChildTail( m_Text );
	m_Text.Hide();
	m_bLoaded = TTRUE;
	return TTRUE;
}

TBOOL AItemCountHudElement_PSP::LoadSquirtCounter( TUINT a_uiWidth, TUINT a_uiHeight, TUINT a_uiRequired )
{
	const TTextureFactory_PSP oFactory;
	T2Texture& rTexture = m_aIcons[ SQUIRTED ];
	if ( !m_bLoaded || !a_uiWidth || !a_uiHeight || !a_uiRequired ||
	     !oFactory.CreateTextureFromFile( rTexture, s_aszItemIcons_PSP[ SQUIRTED ] ) )
		return TFALSE;
	if ( a_uiWidth > rTexture.GetWidth() || a_uiHeight > rTexture.GetHeight() )
	{
		rTexture.Unload();
		return TFALSE;
	}
	m_aSizes[ SQUIRTED ] = { a_uiWidth, a_uiHeight, a_uiRequired };
	return TTRUE;
}

void AItemCountHudElement_PSP::Unload()
{
	if ( m_bLoaded )
		m_Text.RemoveSelf();
	for ( T2Texture& rIcon : m_aIcons )
		rIcon.Unload();
	m_Backing.Unload();
	m_eItem = NONE;
	m_uiCount = 0;
	m_bLoaded = TFALSE;
}

void AItemCountHudElement_PSP::SetCount( Item a_eItem, TUINT a_uiCount )
{
	if ( !m_bLoaded || ( a_eItem == m_eItem && a_uiCount == m_uiCount ) )
		return;
	m_eItem = a_eItem;
	m_uiCount = a_uiCount;
	if ( m_eItem == NONE )
	{
		m_Text.Hide();
		return;
	}
	TCHAR szCount[ TARRAYSIZE( m_wszCount ) ];
	TStringManager::String8Format( szCount, TARRAYSIZE( szCount ), "%u/%u", a_uiCount, m_aSizes[ m_eItem ].uiRequired );
	TStringManager::StringCharToUnicode( m_wszCount, szCount, -1 );
	m_Text.SetTextAndFitWidth( m_wszCount );
	m_Text.Show();
}

void AItemCountHudElement_PSP::Render( TRenderInterface_PSP& a_rRenderer ) const
{
	if ( m_eItem == NONE )
		return;
	T2GUIElement* pRoot = AGUI2::GetRootElement();
	const TFLOAT fScaleX = TRenderInterface_PSP::SCREEN_WIDTH / pRoot->GetWidth();
	const TFLOAT fScaleY = TRenderInterface_PSP::SCREEN_HEIGHT / pRoot->GetHeight();
	const TFLOAT fX = TRenderInterface_PSP::SCREEN_WIDTH - m_uiBackingWidth * fScaleX;
	const Icon& rIcon = m_aSizes[ m_eItem ];
	const TFLOAT fIconY = m_fBackingY + ( TFLOAT( m_uiBackingHeight ) - TFLOAT( rIcon.uiHeight ) ) * 0.5f;
	a_rRenderer.DrawTextureRegion( m_Backing, 0.0f, 0.0f, TFLOAT( m_uiBackingWidth ), TFLOAT( m_uiBackingHeight ),
	                               fX, m_fBackingY * fScaleY, m_uiBackingWidth * fScaleX, m_uiBackingHeight * fScaleY, 0xffffffff );
	a_rRenderer.DrawTextureRegion( m_aIcons[ m_eItem ], 0.0f, 0.0f, TFLOAT( rIcon.uiWidth ), TFLOAT( rIcon.uiHeight ),
	                               fX, fIconY * fScaleY, rIcon.uiWidth * fScaleX, rIcon.uiHeight * fScaleY, 0xffffffff );
}
