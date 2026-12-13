// COOMBIE BODYCAM - raw tables generated from the COOMBIE web client (see CBWebData.cpp)
#pragma once

#include "CoreMinimal.h"

struct FCBWebWeapon
{
	const TCHAR* Variant;
	const TCHAR* Family;   // rifle | smg | shotgun | sniper | lmg | pistol | knife | bat | axe
	const TCHAR* Name;
	const TCHAR* Sfx;
	const TCHAR* Grip;     // rifle | smg | pistol | melee
	float FireInterval;    // seconds between shots
	float Damage;          // already x15 (bodycam HP scale)
	float RangeM;
	float Spread;          // radians
	int32 Pellets;
	uint32 Tracer;
	float Recoil;
	bool bAuto;
	int32 MagSize;
	float ReloadTime;
	bool bMelee;
	float MeleeArc;
	int32 Tier;
	int32 Cost;
	const TCHAR* Desc;
	const TCHAR* Hero;     // signature weapon owner ("" = anyone)
	const TCHAR* Impact;   // flesh | incendiary | shock | explosive | cryo | toxic | heavy
	uint32 Flash;
	float AoeM;
	int32 Chain;
	float StatusChance;
	int32 Pierce;
	// A16/19/21: minigun spin-up
	bool bMinigunSpinUp = false;
	float SpinUpTime = 0.7f;
	float SpinDownTime = 0.5f;
};

struct FCBWebOperator
{
	const TCHAR* Id;
	const TCHAR* Name;
	const TCHAR* ClassId;
	const TCHAR* Role;
	const TCHAR* Special;
	const TCHAR* Icon;
	uint32 Accent;
	float Scale;
	float Speed;   // web m/s
	int32 Hp;
	const TCHAR* Weapon;  // default weapon variant
	const TCHAR* Gender;
};

struct FCBWebZombie
{
	const TCHAR* Id;
	const TCHAR* Name;
	float Hp;       // already x15
	float Speed;    // web m/s
	float Damage;   // per hit (player HP scale is 1:1 with the web)
	float Scale;
	float EngageM;
	int32 Xp;
};

namespace CBWeb
{
	const TArray<FCBWebWeapon>& Weapons();
	const TArray<FCBWebOperator>& Operators();
	const TArray<FCBWebZombie>& Zombies();
}
