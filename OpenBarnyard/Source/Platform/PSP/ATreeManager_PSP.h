#pragma once

#include <Platform/PSP/TRenderInterface_PSP.h>

class ATreeManager_PSP
{
public:
	TBOOL Load();
	TBOOL LoadRow( const TCHAR* a_szRow );
	void Unload();
	TUINT Render( Toshi::TRenderInterface_PSP& a_rRenderer, const Toshi::TRenderCamera_PSP& a_rCamera,
	              TUINT& a_rDraws, TUINT& a_rFadedTrees ) const;
	TUINT GetResidentCount() const { return m_uiInstanceCount; }
	const TCHAR* GetFailedPath() const { return m_szPath; }

private:
	static constexpr TUINT NUM_FAMILIES = 8;
	static constexpr TUINT MAX_INSTANCES = 1302;
	static constexpr TUINT MAX_MESHES = 48;
	static constexpr TUINT MAX_TEXTURES = 32;

	struct Family
	{
		TUINT16 uiFirstMesh;
		TUINT16 uiMeshCount;
		TFLOAT fGroundOffset;
		TFLOAT fRadius;
	};
	struct Material
	{
		TUINT8 uiTexture;
		TUINT8 uiLODMask;
		TUINT8 uiAddressU;
		TUINT8 uiAddressV;
	};
	struct Instance
	{
		TFLOAT aRotation[ 4 ];
		TFLOAT aPosition[ 3 ];
		TFLOAT fScale;
		TUINT32 uiFamily;
	};

	TUINT RenderInstance( Toshi::TRenderInterface_PSP& a_rRenderer, const Instance& a_rTree,
	                      TUINT a_uiLOD, TUINT8 a_uiOpacity ) const;

	Toshi::TModel_PSP m_aModels[ MAX_MESHES ];
	Toshi::T2Texture m_aTextures[ MAX_TEXTURES ];
	Family m_aFamilies[ NUM_FAMILIES ];
	Material m_aMaterials[ MAX_MESHES ];
	Instance m_aInstances[ MAX_INSTANCES ];
	TUINT m_uiMeshCount = 0;
	TUINT m_uiTextureCount = 0;
	TUINT m_uiInstanceCount = 0;
	TBOOL m_bCanFade = TFALSE;
	TCHAR m_szPath[ 80 ] = {};
};
