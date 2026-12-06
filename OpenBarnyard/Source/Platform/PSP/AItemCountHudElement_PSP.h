#pragma once

#include "GUI/AGUI2TextBox.h"

#include <Platform/PSP/T2Texture_PSP.h>
#include <Platform/PSP/TRenderInterface_PSP.h>

class AItemCountHudElement_PSP
{
public:
	enum Item : TUINT
	{
		RECIPE_ROCK,
		APPLE,
		FLOUR,
		SQUIRTED,
		NUM_ITEMS,
		NONE = NUM_ITEMS
	};

	static const TCHAR* GetDataPath();
	~AItemCountHudElement_PSP() { Unload(); }
	TBOOL Load();
	TBOOL LoadSquirtCounter( TUINT a_uiWidth, TUINT a_uiHeight, TUINT a_uiRequired );
	void Unload();
	void SetCount( Item a_eItem, TUINT a_uiCount = 0 );
	void Render( Toshi::TRenderInterface_PSP& a_rRenderer ) const;

private:
	struct Icon
	{
		TUINT32 uiWidth;
		TUINT32 uiHeight;
		TUINT32 uiRequired;
	};

	Toshi::T2Texture m_Backing;
	Toshi::T2Texture m_aIcons[ NUM_ITEMS ];
	AGUI2TextBox m_Text;
	Icon m_aSizes[ NUM_ITEMS ];
	TUINT32 m_uiBackingWidth = 0;
	TUINT32 m_uiBackingHeight = 0;
	TFLOAT m_fBackingY = 0.0f;
	Item m_eItem = NONE;
	TUINT m_uiCount = 0;
	TWCHAR m_wszCount[ 16 ];
	TBOOL m_bLoaded = TFALSE;
};
