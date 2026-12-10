#include "CBWeaponModels.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/MeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Modules/ModuleManager.h"

namespace CBWeaponModels
{
	static const FCBGunModel Models[] = {
		{ TEXT("pistol"), TEXT("pistol_full_west"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0874f, 0.1809f) },
		{ TEXT("viper9"), TEXT("pistol_compact_west"), 0x9a9488, true, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0714f, 0.1593f) },
		{ TEXT("magnum44"), TEXT("pistol_full_east"), 0xc8ccd0, true, 1.15f, 0, 0.000f, FVector(0.0000f, 0.0884f, 0.1817f) },
		{ TEXT("flare"), TEXT("pistol_compact_east"), 0x8a6a58, true, 1.00f, 0xff6a1a, 0.000f, FVector(0.0000f, 0.0729f, 0.1405f) },
		{ TEXT("arc_pistol"), TEXT("pistol_full_west"), 0x6f7c8c, true, 1.00f, 0x5cc8ff, 0.000f, FVector(0.0000f, 0.0874f, 0.1809f) },
		{ TEXT("smg"), TEXT("smg_full_west"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.1061f, 0.3223f) },
		{ TEXT("vector"), TEXT("smg_compact_west"), 0x8a8a6a, true, 1.00f, 0, 0.000f, FVector(0.0000f, 0.1184f, 0.2213f) },
		{ TEXT("compact_mp"), TEXT("smg_compact_east"), 0xffffff, false, 1.00f, 0, 0.140f, FVector(0.0000f, 0.1339f, 0.3357f) },
		{ TEXT("cryo_smg"), TEXT("smg_full_east"), 0xe4edf2, true, 1.00f, 0x7fe0ff, 0.000f, FVector(0.0000f, 0.1064f, 0.3435f) },
		{ TEXT("bulldog_pdw"), TEXT("smg_full_east"), 0x8c8466, true, 1.00f, 0, 0.000f, FVector(0.0000f, 0.1064f, 0.3435f) },
		{ TEXT("toxin_smg"), TEXT("smg_compact_west"), 0x6f8a4a, true, 1.00f, 0x9cff2e, 0.000f, FVector(0.0000f, 0.1184f, 0.2213f) },
		{ TEXT("rifle"), TEXT("rifle_assault_west"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.1168f, 0.3992f) },
		{ TEXT("carbine_m4"), TEXT("rifle_battle_west"), 0x8f8a7c, true, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0904f, 0.5194f) },
		{ TEXT("ak_ravager"), TEXT("rifle_assault_east"), 0x5c5e60, true, 1.00f, 0, 0.000f, FVector(0.0000f, 0.1007f, 0.4722f) },
		{ TEXT("bullpup_f2"), TEXT("rifle_battle_east"), 0x7a8060, true, 1.00f, 0, 0.000f, FVector(0.0000f, 0.1102f, 0.4648f) },
		{ TEXT("dmr_burst"), TEXT("sniper_rifle_east"), 0x9aa0a6, true, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0837f, 0.5483f) },
		{ TEXT("inferno_ar"), TEXT("rifle_assault_west"), 0x6a4a3a, true, 1.00f, 0xff6a1a, 0.000f, FVector(0.0000f, 0.1168f, 0.3992f) },
		{ TEXT("shotgun"), TEXT("shotgun_pump_east"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0383f, 0.6307f) },
		{ TEXT("double_barrel"), TEXT("shotgun_pump_west"), 0xa8a49a, true, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0570f, 0.4324f) },
		{ TEXT("saiga_auto"), TEXT("shotgun_auto_east"), 0x55585c, true, 1.00f, 0, 0.000f, FVector(0.0000f, 0.1168f, 0.4663f) },
		{ TEXT("dragons_breath"), TEXT("shotgun_auto_west"), 0x7a5040, true, 1.00f, 0xff5a1f, 0.000f, FVector(0.0000f, 0.1198f, 0.5030f) },
		{ TEXT("sniper"), TEXT("sniper_rifle_west"), 0x7c8894, true, 1.00f, 0x88eeff, 0.000f, FVector(0.0000f, 0.0814f, 0.6147f) },
		{ TEXT("hunter_bolt"), TEXT("sniper_material_east"), 0x6e6c64, true, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0698f, 0.6058f) },
		{ TEXT("anti_materiel"), TEXT("sniper_material_west"), 0x8a8f78, true, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0941f, 0.8110f) },
		{ TEXT("lmg"), TEXT("rifle_battle_west"), 0x8a8f70, true, 1.28f, 0, 0.000f, FVector(0.0000f, 0.0904f, 0.5194f) },
		{ TEXT("shredder"), TEXT("rifle_battle_west"), 0xffcc55, true, 1.32f, 0xffd06a, 0.000f, FVector(0.0000f, 0.0904f, 0.5194f) },
		{ TEXT("knife"), TEXT("melee_knife"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.2894f) },
		{ TEXT("bat"), TEXT("melee_bat"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.6857f) },
		{ TEXT("axe"), TEXT("melee_axe"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.7089f) },
		{ TEXT("machete"), TEXT("melee_machete"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.4513f) },
		{ TEXT("sirt_pompasi"), TEXT("smg_compact_east"), 0x9aa63a, true, 1.00f, 0x9cff2e, 0.140f, FVector(0.0000f, 0.1339f, 0.3357f) },
		{ TEXT("civi_tabancasi"), TEXT("smg_full_west"), 0xd9a514, true, 1.08f, 0, 0.000f, FVector(0.0000f, 0.1061f, 0.3223f) },
		{ TEXT("boru_havan"), TEXT("shotgun_pump_west"), 0x8a6a52, true, 1.22f, 0, 0.000f, FVector(0.0000f, 0.0570f, 0.4324f) },
		{ TEXT("kara_tufek"), TEXT("rifle_battle_east"), 0x6a6e52, true, 1.25f, 0, 0.000f, FVector(0.0000f, 0.1102f, 0.4648f) },
		{ TEXT("sahin_karabina"), TEXT("rifle_battle_west"), 0x6e8aa4, true, 1.00f, 0x5ee0ff, 0.000f, FVector(0.0000f, 0.0904f, 0.5194f) },
		{ TEXT("mezbaha"), TEXT("shotgun_pump_east"), 0x9a4a40, true, 1.08f, 0, 0.000f, FVector(0.0000f, 0.0383f, 0.6307f) },
		{ TEXT("nazar_puskurtucu"), TEXT("smg_full_east"), 0x8a6aa8, true, 1.00f, 0xb26bff, 0.000f, FVector(0.0000f, 0.1064f, 0.3435f) },
		{ TEXT("altin_kartal"), TEXT("pistol_full_east"), 0xe8c050, true, 1.25f, 0, 0.000f, FVector(0.0000f, 0.0884f, 0.1817f) },
		{ TEXT("sok_pdw"), TEXT("smg_compact_west"), 0x6e7c8c, true, 1.00f, 0x5cc8ff, 0.000f, FVector(0.0000f, 0.1184f, 0.2213f) },
		{ TEXT("buzul_bullpup"), TEXT("rifle_battle_east"), 0xe4edf2, true, 1.00f, 0x7fe0ff, 0.000f, FVector(0.0000f, 0.1102f, 0.4648f) },
		{ TEXT("g3_avci"), TEXT("sniper_rifle_east"), 0x7a7a62, true, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0837f, 0.5483f) },
		{ TEXT("frag12"), TEXT("shotgun_auto_west"), 0x6a5a50, true, 1.00f, 0xff7a2a, 0.000f, FVector(0.0000f, 0.1198f, 0.5030f) },
		{ TEXT("rail_tufegi"), TEXT("sniper_material_west"), 0x5a6a7a, true, 1.08f, 0x5ee0ff, 0.000f, FVector(0.0000f, 0.0941f, 0.8110f) },
		{ TEXT("cehennem_m60"), TEXT("rifle_assault_east"), 0x7a5040, true, 1.22f, 0xff6a1a, 0.000f, FVector(0.0000f, 0.1007f, 0.4722f) },
		{ TEXT("katana"), TEXT("melee_machete"), 0xeef2f6, true, 1.30f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.4513f) },
		{ TEXT("balyoz"), TEXT("melee_bat"), 0x7a7a7a, true, 1.15f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.6857f) },
	};

	const FCBGunModel* Find(const FString& Variant, bool bMelee, int32 ArchetypeIndex)
	{
		for (const FCBGunModel& M : Models)
		{
			if (Variant.Equals(M.Variant, ESearchCase::IgnoreCase)) return &M;
		}
		// unknown variant: family default (Rifle, Carbine, SMG, Shotgun, Sniper, LMG, Pistol, Melee)
		static const TCHAR* Family[] = { TEXT("rifle"), TEXT("carbine_m4"), TEXT("smg"), TEXT("shotgun"), TEXT("sniper"), TEXT("lmg"), TEXT("pistol"), TEXT("knife") };
		const FString F = bMelee ? FString(TEXT("knife")) : FString(Family[FMath::Clamp(ArchetypeIndex, 0, 7)]);
		for (const FCBGunModel& M : Models)
		{
			if (F.Equals(M.Variant)) return &M;
		}
		return nullptr;
	}

	UStaticMesh* LoadMesh(const TCHAR* File)
	{
		static TMap<FString, UStaticMesh*> Cache;
		if (UStaticMesh** C = Cache.Find(File)) return *C;
		UStaticMesh* Found = nullptr;
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName(*FString::Printf(TEXT("/Game/CB/Weapons/%s"), File)), Assets, true);
		for (const FAssetData& D : Assets)
		{
			if (UStaticMesh* M = Cast<UStaticMesh>(D.GetAsset())) { Found = M; break; }
		}
		if (Found) Found->AddToRoot();
		Cache.Add(File, Found);
		return Found;
	}

	UStaticMesh* LoadPart(const TCHAR* File, const TCHAR* Suffix)
	{
		static TMap<FString, UStaticMesh*> Cache;
		const FString Key = FString(File) + Suffix;
		if (UStaticMesh** C = Cache.Find(Key)) return *C;
		UStaticMesh* Found = nullptr;
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName(*FString::Printf(TEXT("/Game/CB/Weapons/Parts/%s"), *Key)), Assets, true);
		for (const FAssetData& D : Assets)
		{
			if (UStaticMesh* M = Cast<UStaticMesh>(D.GetAsset())) { Found = M; break; }
		}
		if (Found) Found->AddToRoot();
		Cache.Add(Key, Found);
		return Found;
	}

	void PolishMesh(UMeshComponent* Mesh, const FCBGunModel* Model, bool bMelee)
	{
		if (!Mesh) return;

		// Always MID the imported slot materials so albedo/normals stay. MI_Gun alone = cream brick.
		const FLinearColor Tint = Model
			? FLinearColor(FColor((Model->Tint >> 16) & 255, (Model->Tint >> 8) & 255, Model->Tint & 255))
			: FLinearColor::White;
		const FLinearColor Glow = (Model && Model->Glow)
			? FLinearColor(FColor((Model->Glow >> 16) & 255, (Model->Glow >> 8) & 255, Model->Glow & 255))
			: FLinearColor::Black;

		const int32 Num = Mesh->GetNumMaterials();
		for (int32 i = 0; i < Num; ++i)
		{
			FString Slot = Mesh->GetMaterialSlotNames().IsValidIndex(i)
				? Mesh->GetMaterialSlotNames()[i].ToString().ToLower()
				: FString();
			if (Slot.IsEmpty() && Mesh->GetMaterial(i)) Slot = Mesh->GetMaterial(i)->GetName().ToLower();

			// The CC0 gun glbs are untextured white (baseColorFactor 1,1,1) -> imported materials render light grey
			// and ignore Tint. Put every slot on the plain PBR colour master instead and give it a real finish.
			static TWeakObjectPtr<UMaterialInterface> ColorMaster;
			if (!ColorMaster.IsValid())
				ColorMaster = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CB/Materials/M_CB_Color.M_CB_Color"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			UMaterialInstanceDynamic* MID = ColorMaster.IsValid()
				? UMaterialInstanceDynamic::Create(ColorMaster.Get(), Mesh)
				: Mesh->CreateAndSetMaterialInstanceDynamic(i);
			if (!MID) continue;
			Mesh->SetMaterial(i, MID);

			const bool bWood = Slot.Contains(TEXT("wood"));
			const bool bPolymer = Slot.Contains(TEXT("polymer")) || Slot.Contains(TEXT("plastic")) || Slot.Contains(TEXT("rubber"));
			const bool bBrass = Slot.Contains(TEXT("brass")) || Slot.Contains(TEXT("gold")) || Slot.Contains(TEXT("copper"));
			const float Metallic = bWood ? 0.f : (bPolymer ? 0.f : (bBrass ? 0.9f : 0.55f));
			const float Roughness = bMelee ? 0.3f : (bWood ? 0.55f : (bPolymer ? 0.6f : 0.42f));

			MID->SetScalarParameterValue(TEXT("Roughness"), Roughness);
			MID->SetScalarParameterValue(TEXT("Metallic"), Metallic);
			MID->SetScalarParameterValue(TEXT("Specular"), 0.85f);
			MID->SetScalarParameterValue(TEXT("RoughnessMin"), FMath::Max(0.03f, Roughness - 0.08f));
			MID->SetScalarParameterValue(TEXT("TexAmount"), 1.f);
			MID->SetScalarParameterValue(TEXT("NormalIntensity"), 1.35f);
			MID->SetScalarParameterValue(TEXT("NormalStrength"), 1.35f);

			// Real-world finishes only: the web's per-hero neon tints / glow are not used in the bodycam build.
			// Parkerized steel, black polymer, oiled wood, brass.
			// linear albedo: real gun steel / polymer are very dark; the old 0.3 grey + high metal mirrored the sky (white-blue guns)
			FLinearColor Finish(0.06f, 0.062f, 0.066f);
			if (bPolymer) Finish = FLinearColor(0.035f, 0.035f, 0.033f);
			else if (bWood) Finish = FLinearColor(0.22f, 0.12f, 0.06f);
			else if (bBrass) Finish = FLinearColor(0.75f, 0.55f, 0.25f);
			else if (bMelee) Finish = FLinearColor(0.35f, 0.35f, 0.36f);
			MID->SetVectorParameterValue(TEXT("Tint"), Finish);
			MID->SetVectorParameterValue(TEXT("BaseColor"), Finish);
			MID->SetVectorParameterValue(TEXT("Color"), Finish);
			MID->SetVectorParameterValue(TEXT("GlowColor"), FLinearColor::Black);
			MID->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor::Black);
			MID->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.f);
			(void)Tint;
			(void)Glow;
		}
	}
}
