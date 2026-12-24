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
		// BarrelAxis is informational only; placement uses the bounds (sfw_ barrel = UE +Y)
		{ TEXT("pistol"), TEXT("sfw_pistol_m9"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0650f, 0.1820f), 0 },
		{ TEXT("viper9"), TEXT("sfw_usp"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0300f, 0.1550f), 0 },
		{ TEXT("magnum44"), TEXT("sfw_magnum"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0450f, 0.2080f), 0 },
		{ TEXT("flare"), TEXT("sfw_flare"), 0xffffff, false, 1.00f, 0xff6a1a, 0.000f, FVector(0.0000f, 0.0300f, 0.2000f), 0 },
		{ TEXT("arc_pistol"), TEXT("sfw_m1911"), 0xffffff, false, 1.00f, 0x5cc8ff, 0.000f, FVector(0.0000f, 0.0200f, 0.1730f), 0 },
		{ TEXT("smg"), TEXT("sfw_smg_mp5"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0700f, 0.4050f), 0 },
		{ TEXT("vector"), TEXT("sfw_vector"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0050f, 0.3750f), 0 },
		{ TEXT("thumper_gl"), TEXT("sfw_m32"), 0xffffff, false, 1.00f, 0xffaa33, 0.000f, FVector(0.0000f, 0.0100f, 0.4800f), 0 },
		{ TEXT("compact_mp"), TEXT("sfw_mac10"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0300f, 0.1850f), 0 },
		{ TEXT("cryo_smg"), TEXT("sfw_ump"), 0xffffff, false, 1.00f, 0x7fe0ff, 0.000f, FVector(0.0000f, 0.0400f, 0.4300f), 0 },
		{ TEXT("bulldog_pdw"), TEXT("sfw_p90"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.2100f), 0 },
		{ TEXT("toxin_smg"), TEXT("sfw_thompson"), 0xffffff, false, 1.00f, 0x9cff2e, 0.000f, FVector(0.0000f, 0.0700f, 0.4250f), 0 },
		{ TEXT("rifle"), TEXT("rifle_assault_west"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.1168f, 0.3992f), 0 },
		{ TEXT("carbine_m4"), TEXT("sfw_hk416"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0500f, 0.5750f), 0 },
		{ TEXT("ak_ravager"), TEXT("sfw_rifle_ak"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0600f, 0.5100f), 0 },
		{ TEXT("bullpup_f2"), TEXT("sfw_krinkov"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0380f, 0.4420f), 0 },
		{ TEXT("dmr_burst"), TEXT("sfw_m14"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0550f, 0.7350f), 0 },
		{ TEXT("inferno_ar"), TEXT("sfw_scar"), 0xffffff, false, 1.00f, 0xff6a1a, 0.000f, FVector(0.0000f, 0.0450f, 0.5550f), 0 },
		{ TEXT("shotgun"), TEXT("sfw_shotgun_870"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0700f, 0.7800f), 0 },
		{ TEXT("double_barrel"), TEXT("sfw_double_barrel"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0600f, 0.3300f), 0 },
		{ TEXT("saiga_auto"), TEXT("sfw_saiga12"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0500f, 0.6950f), 0 },
		{ TEXT("dragons_breath"), TEXT("sfw_shotgun_m4super"), 0xffffff, false, 1.00f, 0xff5a1f, 0.000f, FVector(0.0000f, 0.0650f, 0.7100f), 0 },
		{ TEXT("sniper"), TEXT("sfw_sniper_hunting"), 0xffffff, false, 1.00f, 0x88eeff, 0.000f, FVector(0.0000f, 0.0500f, 0.8600f), 0 },
		{ TEXT("hunter_bolt"), TEXT("sfw_awm"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0400f, 0.8700f), 0 },
		{ TEXT("anti_materiel"), TEXT("sfw_barrett"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0450f, 1.0850f), 0 },
		{ TEXT("lmg"), TEXT("sfw_rpk"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0400f, 0.7450f), 0 },
		{ TEXT("shredder"), TEXT("sfw_minigun"), 0xffffff, false, 1.00f, 0xffd06a, 0.000f, FVector(0.0000f, -0.0500f, 0.8800f), 0 },
		{ TEXT("knife"), TEXT("melee_knife"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.2894f), 0 },
		{ TEXT("bat"), TEXT("melee_bat"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.6857f), 0 },
		{ TEXT("axe"), TEXT("melee_axe"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.7089f), 0 },
		{ TEXT("machete"), TEXT("melee_machete"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.4513f), 0 },
		{ TEXT("sirt_pompasi"), TEXT("sfw_skorpion"), 0xffffff, false, 1.00f, 0x9cff2e, 0.000f, FVector(0.0000f, 0.0450f, 0.2100f), 0 },
		{ TEXT("civi_tabancasi"), TEXT("sfw_nailgun"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0350f, 0.3900f), 0 },
		{ TEXT("boru_havan"), TEXT("sfw_m79"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0300f, 0.4300f), 0 },
		{ TEXT("kara_tufek"), TEXT("sfw_pkm"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0450f, 0.8300f), 0 },
		{ TEXT("sahin_karabina"), TEXT("sfw_g36c"), 0xffffff, false, 1.00f, 0x5ee0ff, 0.000f, FVector(0.0000f, 0.0500f, 0.4250f), 0 },
		{ TEXT("mezbaha"), TEXT("sfw_spas12"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0550f, 0.7300f), 0 },
		{ TEXT("nazar_puskurtucu"), TEXT("sfw_uzi"), 0xffffff, false, 1.00f, 0xb26bff, 0.000f, FVector(0.0000f, 0.0800f, 0.3400f), 0 },
		{ TEXT("altin_kartal"), TEXT("sfw_deagle"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0300f, 0.2100f), 0 },
		{ TEXT("sok_pdw"), TEXT("sfw_smg_mp7"), 0xffffff, false, 1.00f, 0x5cc8ff, 0.000f, FVector(0.0000f, 0.0850f, 0.3850f), 0 },
		{ TEXT("buzul_bullpup"), TEXT("sfw_aug"), 0xffffff, false, 1.00f, 0x7fe0ff, 0.000f, FVector(0.0000f, 0.0700f, 0.3900f), 0 },
		{ TEXT("g3_avci"), TEXT("sfw_g3"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0850f, 0.6250f), 0 },
		{ TEXT("frag12"), TEXT("sfw_aa12"), 0xffffff, false, 1.00f, 0xff7a2a, 0.000f, FVector(0.0000f, 0.0550f, 0.6200f), 0 },
		{ TEXT("rail_tufegi"), TEXT("sfw_railgun"), 0xffffff, false, 1.00f, 0x5ee0ff, 0.000f, FVector(0.0000f, 0.0450f, 0.7400f), 0 },
		{ TEXT("cehennem_m60"), TEXT("sfw_m60"), 0xffffff, false, 1.00f, 0xff6a1a, 0.000f, FVector(0.0000f, 0.0300f, 0.7900f), 0 },
		{ TEXT("katana"), TEXT("melee_katana"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.7970f), 0 },
		{ TEXT("balyoz"), TEXT("melee_balyoz"), 0xffffff, false, 1.00f, 0, 0.000f, FVector(0.0000f, 0.0000f, 0.8000f), 0 },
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

	float CentreLineFor(const TCHAR* File)
	{
		// measured on the glbs: x of the barrel / sights in cm. glTF +x is the gun's left, so it is negated for Unreal's +Y = right
		struct FLine { const TCHAR* File; float X; };
		static const FLine Lines[] = {
			{ TEXT("sfw_smg_mp5"), -0.13f },
			{ TEXT("sfw_smg_mp7"), 1.54f },
			{ TEXT("sfw_rpk"), 0.47f },
			{ TEXT("sfw_pkm"), 1.36f },
			{ TEXT("sfw_deagle"), -0.17f },
			{ TEXT("sfw_usp"), -0.16f },
			{ TEXT("sfw_m1911"), -0.06f },
			{ TEXT("sfw_krinkov"), -0.39f },
			{ TEXT("sfw_scar"), -0.26f },
			{ TEXT("sfw_g36c"), 0.23f },
			{ TEXT("sfw_aug"), -0.84f },
			{ TEXT("sfw_m14"), 0.27f },
			{ TEXT("sfw_ump"), 0.60f },
			{ TEXT("sfw_thompson"), 0.34f },
			{ TEXT("sfw_spas12"), 0.64f },
			{ TEXT("sfw_saiga12"), 1.23f },
			{ TEXT("sfw_awm"), 1.98f },
			{ TEXT("sfw_railgun"), 2.07f },
			{ TEXT("sfw_vector"), -0.58f },
			{ TEXT("sfw_barrett"), 1.80f },
			{ TEXT("sfw_shotgun_870"), -0.10f },
			{ TEXT("sfw_shotgun_m4super"), 0.84f },
		};
		for (const FLine& L : Lines) if (FCString::Stricmp(L.File, File) == 0) return -L.X;
		return 0.f;
	}

	bool SightFor(const TCHAR* File, FVector2D& Out)
	{
		// measured on the normalised glbs (SourceArt/Weapons/sfw_*.glb): metres from the grip origin
		struct FSight { const TCHAR* File; float Fwd; float Up; };
		static const FSight Sights[] = {
			{ TEXT("sfw_pistol_m9"), 0.000f, 0.087f },        // rear notch
			{ TEXT("sfw_smg_mp5"), -0.020f, 0.135f },         // drum diopter
			{ TEXT("sfw_smg_mp7"), -0.150f, 0.155f },         // flip-up rear sight
			{ TEXT("sfw_rpk"), 0.185f, 0.090f },              // AK tangent rear notch
			{ TEXT("sfw_pkm"), 0.070f, 0.104f },
			{ TEXT("sfw_minigun"), 0.110f, 0.030f },          // over the receiver (no sights)
			{ TEXT("sfw_deagle"), -0.020f, 0.059f },
			{ TEXT("sfw_p90"), -0.090f, 0.095f },             // reflex sight
			{ TEXT("sfw_magnum"), 0.010f, 0.058f },
			{ TEXT("sfw_usp"), -0.020f, 0.048f },
			{ TEXT("sfw_m1911"), -0.015f, 0.038f },
			{ TEXT("sfw_flare"), 0.025f, 0.063f },
			{ TEXT("sfw_nailgun"), -0.070f, 0.070f },
			{ TEXT("sfw_hk416"), 0.025f, 0.107f },
			{ TEXT("sfw_krinkov"), 0.188f, 0.085f },
			{ TEXT("sfw_scar"), -0.015f, 0.133f },
			{ TEXT("sfw_g36c"), 0.065f, 0.120f },             // carry-handle sight
			{ TEXT("sfw_aug"), 0.040f, 0.165f },              // scope
			{ TEXT("sfw_m14"), 0.065f, 0.075f },
			{ TEXT("sfw_g3"), -0.100f, 0.163f },               // scope
			{ TEXT("sfw_ump"), 0.030f, 0.107f },              // red-dot
			{ TEXT("sfw_thompson"), -0.115f, 0.098f },        // rear aperture
			{ TEXT("sfw_skorpion"), -0.020f, 0.077f },
			{ TEXT("sfw_uzi"), -0.170f, 0.141f },
			{ TEXT("sfw_double_barrel"), 0.100f, 0.070f },     // rib + bead
			{ TEXT("sfw_spas12"), 0.270f, 0.088f },
			{ TEXT("sfw_saiga12"), 0.095f, 0.098f },
			{ TEXT("sfw_aa12"), -0.030f, 0.160f },             // red-dot
			{ TEXT("sfw_m79"), 0.245f, 0.070f },
			{ TEXT("sfw_awm"), -0.050f, 0.115f },              // scope
			{ TEXT("sfw_railgun"), 0.100f, 0.118f },
			{ TEXT("sfw_m60"), 0.140f, 0.130f },
			{ TEXT("sfw_m32"), 0.130f, 0.125f },              // red-dot
			{ TEXT("sfw_vector"), 0.040f, 0.065f },           // red-dot
			{ TEXT("sfw_mac10"), -0.010f, 0.060f },
			{ TEXT("sfw_barrett"), -0.015f, 0.133f },         // iron sights (no scope on this model)
			{ TEXT("sfw_rifle_ak"), 0.170f, 0.114f },         // iron sights: rear notch -> front post tip (optic removed)
			{ TEXT("sfw_lmg_m249"), -0.060f, 0.155f },        // scope eyepiece axis
			{ TEXT("sfw_shotgun_870"), 0.150f, 0.090f },      // rib / bead line
			{ TEXT("sfw_shotgun_m4super"), 0.080f, 0.092f },  // ghost-ring aperture
			{ TEXT("sfw_sniper_hunting"), 0.010f, 0.100f },   // scope eyepiece axis
		};
		for (const FSight& S : Sights)
		{
			if (FCString::Stricmp(S.File, File) == 0) { Out = FVector2D(S.Fwd, S.Up); return true; }
		}
		return false;
	}

	UStaticMesh* LoadMesh(const TCHAR* File)
	{
		// A22.2: weak refs - a weapon re-import in the running editor destroys the old mesh (dangling pointer crash)
		static TMap<FString, TWeakObjectPtr<UStaticMesh>> Cache;
		if (TWeakObjectPtr<UStaticMesh>* C = Cache.Find(File); C && C->IsValid()) return C->Get(); // A21.9: misses are not cached
		UStaticMesh* Found = nullptr;
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName(*FString::Printf(TEXT("/Game/CB/Weapons/%s"), File)), Assets, true);
		for (const FAssetData& D : Assets)
		{
			if (UStaticMesh* M = Cast<UStaticMesh>(D.GetAsset())) { Found = M; break; }
		}
		if (Found) { Found->AddToRoot(); Cache.Add(File, Found); }
		return Found;
	}

	UStaticMesh* LoadPart(const TCHAR* File, const TCHAR* Suffix)
	{
		static TMap<FString, TWeakObjectPtr<UStaticMesh>> Cache; // A22.2: weak (re-import safe)
		const FString Key = FString(File) + Suffix;
		// A21.9: only hits are cached - a cached miss outlived a later import (minigun _barrel stayed 'missing' until restart)
		if (TWeakObjectPtr<UStaticMesh>* C = Cache.Find(Key); C && C->IsValid()) return C->Get();
		UStaticMesh* Found = nullptr;
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName(*FString::Printf(TEXT("/Game/CB/Weapons/Parts/%s"), *Key)), Assets, true);
		for (const FAssetData& D : Assets)
		{
			if (UStaticMesh* M = Cast<UStaticMesh>(D.GetAsset())) { Found = M; break; }
		}
		if (Found) { Found->AddToRoot(); Cache.Add(Key, Found); }
		return Found;
	}

	void PolishMesh(UMeshComponent* Mesh, const FCBGunModel* Model, bool bMelee)
	{
		if (!Mesh) return;
		// Real textured models (Sketchfab CC BY, files "sfw_*"): keep their own PBR materials untouched.
		if (Model && FString(Model->File).StartsWith(TEXT("sfw_")))
		{
			Mesh->EmptyOverrideMaterials();
			return;
		}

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
