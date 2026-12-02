#pragma once

#include <Math/TMatrix44.h>
#include <Platform/PSP/TRenderInterface_PSP.h>

class AWindmillHelper_PSP
{
public:
	TBOOL Load( TBOOL a_bAnimateSign );
	void Unload();
	void Update( const Toshi::TRenderCamera_PSP& a_rCamera, TFLOAT a_fDeltaTime );
	TUINT Render( Toshi::TRenderInterface_PSP& a_rRenderer, const Toshi::TRenderCamera_PSP& a_rCamera ) const;
	TUINT GetObjectCount() const { return m_uiMeshCount != 0 ? NUM_PLACEMENTS : 0; }
	const TCHAR* GetFailedPath() const { return m_szPath; }

private:
	static constexpr TUINT MAX_MESHES = 24;
	static constexpr TUINT MAX_TEXTURES = 12;

	enum FamilyId
	{
		WINDMILL_TAIL,
		WINDMILL_BLADES,
		WEATHERVANE_BASE,
		WEATHERVANE_POINTER,
		WATER_WHEEL,
		BARN_SIGN,
		NUM_FAMILIES
	};

	enum PlacementId
	{
		WINDMILL_01,
		WINDMILL_02,
		WEATHERVANE,
		WHEEL,
		SIGN,
		NUM_PLACEMENTS
	};

	struct Family
	{
		TUINT16 uiFirstMesh;
		TUINT16 uiMeshCount;
	};

	struct Material
	{
		TUINT8 uiTexture;
		TUINT8 uiAlpha;
		TUINT8 uiAddressU;
		TUINT8 uiAddressV;
	};

	struct Placement
	{
		Toshi::TMatrix44 oLocator;
		TFLOAT fScale;
		TFLOAT fYaw;
		TFLOAT fTargetYaw;
		TFLOAT fPhase;
	};

	TUINT DrawFamily( Toshi::TRenderInterface_PSP& a_rRenderer, FamilyId a_eFamily, const Toshi::TMatrix44& a_rWorld,
	                  TUINT8 a_uiOpacity ) const;

	Placement m_aPlacements[ NUM_PLACEMENTS ];
	Toshi::TMatrix44 m_oBladesAttachment;
	Toshi::TMatrix44 m_oPointerAttachment;
	Family m_aFamilies[ NUM_FAMILIES ];
	Material m_aMaterials[ MAX_MESHES ];
	Toshi::TModel_PSP m_aMeshes[ MAX_MESHES ];
	Toshi::T2Texture m_aTextures[ MAX_TEXTURES ];
	TUINT m_uiMeshCount = 0;
	TUINT m_uiTextureCount = 0;
	TBOOL m_bAnimateSign = TFALSE;
	TCHAR m_szPath[ 88 ] = {};
};
