#pragma once

#include "GUI/AGUI2TextBox.h"

#include <Math/TMatrix44.h>
#include <Platform/PSP/TRenderInterface_PSP.h>
#include <Platform/PSP/TModel_PSP.h>
#include <Platform/PSP/T2Texture_PSP.h>

class ARecipeRock_PSP
{
public:
	static const TCHAR* GetDataPath();
	TBOOL Load();
	void Unload();
	TBOOL Collect( const Toshi::TVector4& a_rPosition );
	void ClosePage();
	TUINT Render( Toshi::TRenderInterface_PSP& a_rRenderer, const Toshi::TRenderCamera_PSP& a_rCamera ) const;
	void RenderPage( Toshi::TRenderInterface_PSP& a_rRenderer ) const;
	TBOOL IsPageOpen() const { return m_bPageOpen; }
	TBOOL HasRecipe() const { return m_iCollectedRock >= 0; }
	TUINT GetReply() const;
	TUINT GetSpeakerMessage() const { return m_Data.uiSpeakerMessage; }
	TUINT GetAcknowledgedElement() const { return m_bAcknowledged ? m_Data.uiQuestElement : 0; }
	void AcknowledgeRecipe();

private:
	struct Data
	{
		TFLOAT fRadius;
		TUINT32 uiRocks;
		TUINT32 uiRecipes;
		TUINT32 uiFoundReply;
		TUINT32 uiMissingReply;
		TUINT32 uiQuestElement;
		TUINT32 uiSpeakerMessage;
		TUINT32 uiRecipeMessage;
		TUINT32 auiIngredientMessages[ 3 ];
	};

	struct Placement
	{
		Toshi::TMatrix44 oWorld;
		TFLOAT fScale;
	};

	TBOOL OpenPage();

	static constexpr TUINT MAX_ROCKS = 64;
	Data m_Data = {};
	Placement m_aPlacements[ MAX_ROCKS ];
	Toshi::TModel_PSP m_Model;
	Toshi::T2Texture m_RockTexture;
	Toshi::T2Texture m_PageTexture;
	AGUI2TextBox m_PageNumber;
	AGUI2TextBox m_RecipeName;
	AGUI2TextBox m_Ingredients;
	AGUI2TextBox m_Prompt;
	TWCHAR m_wszPageNumber[ 96 ];
	TWCHAR m_wszIngredients[ 128 ];
	TWCHAR m_wszPrompt[ 96 ];
	TINT m_iCollectedRock = -1;
	TBOOL m_bPageOpen = TFALSE;
	TBOOL m_bAcknowledged = TFALSE;
};
