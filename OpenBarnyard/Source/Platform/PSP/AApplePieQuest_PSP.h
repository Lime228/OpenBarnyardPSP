#pragma once

#include "ASSeqTerrain_PSP.h"
#include "GUI/AGUI2TextBox.h"
#include "Input/AInputMap.h"

class ASimPlayer_PSP;
class ATerrainCollision_PSP;

class AApplePieQuest_PSP
{
public:
	enum Element : TUINT
	{
		RECIPE = 1,
		APPLES,
		FLOUR,
		PIE,
	};

	static const TCHAR* GetDataPath();
	TBOOL Load();
	void Unload();
	void Update( TFLOAT a_fDeltaTime, const ATerrainCollision_PSP& a_rTerrain );
	TBOOL Interact( ASimPlayer_PSP& a_rPlayer, const ATerrainCollision_PSP& a_rTerrain, TBOOL a_bKitchenUnlocked );
	void Render( Toshi::TRenderInterface_PSP& a_rRenderer, const Toshi::TRenderCamera_PSP& a_rCamera ) const;
	void ProcessCookingCommand( AInputCommand a_eCommand );
	TBOOL IsCooking() const { return m_eCooking != COOKING_CLOSED; }
	TUINT GetApples() const { return m_auiInventory[ ITEM_APPLE ]; }
	TUINT GetFlour() const { return m_auiInventory[ ITEM_FLOUR ]; }
	TUINT GetPies() const { return m_uiPies; }
	TUINT GetCoins() const { return m_uiCoins; }
	TUINT GetElement() const { return m_uiElement; }
	TUINT SelectReply() const;
	TBOOL UpdateReply( TUINT a_uiReply, TUINT a_uiPoint );
	TBOOL CheckKitchenEntrance( const Toshi::TVector4& a_rPosition, TBOOL a_bUnlocked );

private:
	enum Item : TUINT
	{
		ITEM_APPLE,
		ITEM_FLOUR,
		ITEM_SACK,
		ITEM_PIE,
		NUM_MODELS,
	};

	enum Reply : TUINT
	{
		APPLES_MISSING,
		APPLES_COLLECTED,
		FLOUR_MISSING,
		FLOUR_COLLECTED,
		PIE_MISSING,
		PIE_DELIVERED,
		NUM_REPLIES,
	};

	enum CookingState
	{
		COOKING_CLOSED,
		COOKING_CHOOSING,
		COOKING_IN_PROGRESS,
		COOKING_RESULT,
	};

	static constexpr TUINT MAX_TREES = 4;
	static constexpr TUINT MAX_SACKS = 32;
	static constexpr TUINT MAX_FRUIT_SLOTS = 64;
	static constexpr TUINT MAX_ENTRY_POINTS = 16;
	static constexpr TUINT PAN_SIZE = 3;

	struct Data
	{
		TUINT32 uiTrees;
		TUINT32 uiSacks;
		TUINT32 uiEntryPoints;
		TUINT32 uiFruitPerTree;
		TUINT32 uiRecipeApples;
		TUINT32 uiRecipeFlour;
		TUINT32 auiReplies[ NUM_REPLIES ];
		TFLOAT afCamera[ 9 ];
	};

	struct Tree
	{
		Toshi::TVector3 vPosition;
		TUINT32 uiSlots;
		Toshi::TVector3 avSlots[ MAX_FRUIT_SLOTS ];
		TFLOAT fRegrowTime;
	};

	struct Sack
	{
		Toshi::TMatrix44 oWorld;
		TFLOAT fFlourChance;
		TUINT32 uiCoins;
	};

	struct Pickup
	{
		Toshi::TVector3 vPosition;
		TFLOAT fGround;
		TFLOAT fVerticalSpeed;
		TFLOAT fLife;
		Item eItem;
	};

	TBOOL IsKitchenEntrance( const Toshi::TVector4& a_rPosition ) const;
	TBOOL OpenKitchen();
	void CloseKitchen();
	void UpdateKitchenLabels();
	void SpawnFruit( Tree& a_rTree, const ATerrainCollision_PSP& a_rTerrain );
	void SpawnPickup( Item a_eItem, const Toshi::TVector3& a_rPosition, TFLOAT a_fGround, TFLOAT a_fLife );

	Data m_Data = {};
	Tree m_aTrees[ MAX_TREES ] = {};
	Sack m_aSacks[ MAX_SACKS ];
	Toshi::TVector2 m_avEntryPoints[ MAX_ENTRY_POINTS ];
	Pickup m_aPickups[ MAX_TREES * MAX_FRUIT_SLOTS + MAX_SACKS ] = {};
	Toshi::TModel_PSP m_aModels[ NUM_MODELS ];
	Toshi::T2Texture m_aTextures[ NUM_MODELS ];
	ASSeqTerrain_PSP m_Kitchen;
	Toshi::TRenderCamera_PSP m_KitchenCamera = {};
	AGUI2TextBox m_aKitchenLabels[ 3 ];
	TWCHAR m_wszIngredient[ 80 ];
	TWCHAR m_wszPan[ 128 ];
	TWCHAR m_wszPrompt[ 120 ];
	TUINT m_aPan[ PAN_SIZE ];
	TUINT m_auiInventory[ 2 ] = {};
	TUINT32 m_uiOpenedSacks = 0;
	TUINT m_uiCoins = 0;
	TUINT m_uiElement = 0;
	TUINT m_uiPanCount = 0;
	TUINT m_uiSelectedIngredient = ITEM_APPLE;
	TUINT m_uiPies = 0;
	TFLOAT m_fKickTime = 0.0f;
	TFLOAT m_fCookingTime = 0.0f;
	TINT m_iKickedTree = -1;
	CookingState m_eCooking = COOKING_CLOSED;
	TBOOL m_bCorrectRecipe = TFALSE;
	TBOOL m_bDeliveredPie = TFALSE;
	TBOOL m_bAtKitchenEntrance = TFALSE;
};
