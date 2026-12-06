#include "World/TMRealWorld.h"

#include "Algo/Reverse.h"
#include "Dom/JsonObject.h"
#include "GameFramework/Pawn.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	enum EFlat : int32 { F_Road, F_Footpath, F_Water, F_Farm, F_Orchard, F_Wood, F_Count };

	FLinearColor FlatColor(int32 S)
	{
		switch (S)
		{
		case F_Road: return FLinearColor(0.045f, 0.045f, 0.05f);
		case F_Footpath: return FLinearColor(0.30f, 0.28f, 0.25f);
		case F_Water: return FLinearColor(0.10f, 0.28f, 0.45f);
		case F_Farm: return FLinearColor(0.30f, 0.34f, 0.12f);
		case F_Orchard: return FLinearColor(0.08f, 0.26f, 0.07f);
		default: return FLinearColor(0.04f, 0.17f, 0.05f);
		}
	}
	// Section 0 = outlines from OpenStreetMap, 1..6 = satellite-detected outlines in six pastel colours.
	FLinearColor SolidColor(int32 S)
	{
		static const FLinearColor C[7] = {
			FLinearColor(0.62f, 0.60f, 0.56f), FLinearColor(0.80f, 0.70f, 0.45f), FLinearColor(0.55f, 0.75f, 0.80f), FLinearColor(0.85f, 0.55f, 0.55f),
			FLinearColor(0.60f, 0.80f, 0.50f), FLinearColor(0.85f, 0.80f, 0.55f), FLinearColor(0.75f, 0.60f, 0.80f) };
		return C[FMath::Clamp(S, 0, 6)];
	}

	bool ReadPts(const TSharedPtr<FJsonValue>& V, TArray<FVector2D>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!V.IsValid() || !V->TryGetArray(Arr)) { return false; }
		Out.Reset(Arr->Num());
		for (const TSharedPtr<FJsonValue>& P : *Arr)
		{
			const TArray<TSharedPtr<FJsonValue>>* XY = nullptr;
			if (P->TryGetArray(XY) && XY->Num() >= 2) { Out.Add(FVector2D((*XY)[0]->AsNumber(), (*XY)[1]->AsNumber())); }
		}
		return Out.Num() >= 2;
	}

	float SignedArea(const TArray<FVector2D>& P)
	{
		double A = 0;
		for (int32 i = 0; i < P.Num(); ++i) { const FVector2D& a = P[i]; const FVector2D& b = P[(i + 1) % P.Num()]; A += a.X * b.Y - b.X * a.Y; }
		return (float)(A * 0.5);
	}

	/** Ear clipping. Input must be positively oriented (SignedArea > 0). Output triangles are positively oriented too. */
	void EarClip(const TArray<FVector2D>& P, TArray<int32>& Out)
	{
		TArray<int32> Idx; for (int32 i = 0; i < P.Num(); ++i) { Idx.Add(i); }
		auto Cross = [&](int32 a, int32 b, int32 c) { return (P[b].X - P[a].X) * (P[c].Y - P[a].Y) - (P[b].Y - P[a].Y) * (P[c].X - P[a].X); };
		auto InTri = [&](const FVector2D& p, int32 a, int32 b, int32 c)
		{
			const double d1 = (p.X - P[b].X) * (P[a].Y - P[b].Y) - (P[a].X - P[b].X) * (p.Y - P[b].Y);
			const double d2 = (p.X - P[c].X) * (P[b].Y - P[c].Y) - (P[b].X - P[c].X) * (p.Y - P[c].Y);
			const double d3 = (p.X - P[a].X) * (P[c].Y - P[a].Y) - (P[c].X - P[a].X) * (p.Y - P[a].Y);
			return !(((d1 < 0) || (d2 < 0) || (d3 < 0)) && ((d1 > 0) || (d2 > 0) || (d3 > 0)));
		};
		int32 Guard = 0;
		while (Idx.Num() > 3 && Guard++ < 100000)
		{
			bool bClipped = false;
			for (int32 k = 0; k < Idx.Num(); ++k)
			{
				const int32 a = Idx[(k + Idx.Num() - 1) % Idx.Num()], b = Idx[k], c = Idx[(k + 1) % Idx.Num()];
				if (Cross(a, b, c) <= 0.f) { continue; }
				bool bEmpty = true;
				for (int32 m : Idx) { if (m != a && m != b && m != c && InTri(P[m], a, b, c)) { bEmpty = false; break; } }
				if (!bEmpty) { continue; }
				Out.Add(a); Out.Add(b); Out.Add(c);
				Idx.RemoveAt(k);
				bClipped = true;
				break;
			}
			if (!bClipped) { break; }   // degenerate outline: give up on the rest
		}
		if (Idx.Num() == 3) { Out.Add(Idx[0]); Out.Add(Idx[1]); Out.Add(Idx[2]); }
	}
}

ATMRealWorld::ATMRealWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;
	Flat = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("FlatLayers"));
	RootComponent = Flat;
	Flat->bUseAsyncCooking = false;
	Flat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flat->SetCastShadow(false);
}

bool ATMRealWorld::GetAnchor(const FString& Name, FVector2D& Out) const
{
	if (const FVector2D* P = Anchors.Find(Name)) { Out = *P; return true; }
	return false;
}

TArray<FVector2D> ATMRealWorld::GetRoute(const FString& Name) const
{
	const TArray<FVector2D>* R = Routes.Find(Name);
	return R ? *R : TArray<FVector2D>();
}

FVector2D ATMRealWorld::InteriorPoint(const TArray<FVector2D>& P)
{
	// The middle of the largest triangle of the outline: always INSIDE it (a plain average can fall outside an L-shaped building).
	TArray<FVector2D> Q = P; if (SignedArea(Q) < 0.f) { Algo::Reverse(Q); }
	TArray<int32> Tri; EarClip(Q, Tri);
	FVector2D Sum = FVector2D::ZeroVector; for (const FVector2D& p : P) { Sum += p; }
	FVector2D Best = Sum / (double)FMath::Max(1, P.Num());
	double BestArea = 0.0;
	for (int32 t = 0; t + 2 < Tri.Num(); t += 3)
	{
		const FVector2D &A = Q[Tri[t]], &B = Q[Tri[t + 1]], &C = Q[Tri[t + 2]];
		const double Area = FMath::Abs((B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X)) * 0.5;
		if (Area > BestArea) { BestArea = Area; Best = (A + B + C) / 3.0; }
	}
	return Best;
}

void ATMRealWorld::ReadCell(FIntPoint Cell, TArray<FFootprint>& Out)
{
	const FCellEntry* E = Directory.Find(Cell);
	if (!E || !TmbHandle) { return; }
	TArray<uint8> Buf; Buf.SetNumUninitialized((int32)E->Length);
	if (!TmbHandle->Seek(TmbDataStart + E->Offset) || !TmbHandle->Read(Buf.GetData(), E->Length)) { return; }
	const float OX = Cell.X * CellSize, OY = Cell.Y * CellSize;
	int32 At = 0;
	for (uint32 b = 0; b < E->Count && At + 4 <= Buf.Num(); ++b)
	{
		FFootprint F;
		F.Cls = FMath::Clamp((int32)Buf[At], 0, 6);
		const int32 N = Buf[At + 1];
		uint16 H; FMemory::Memcpy(&H, &Buf[At + 2], 2); F.Height = (float)H;
		At += 4;
		if (At + N * 4 > Buf.Num()) { break; }
		F.P.Reserve(N);
		for (int32 v = 0; v < N; ++v)
		{
			int16 X, Y; FMemory::Memcpy(&X, &Buf[At], 2); FMemory::Memcpy(&Y, &Buf[At + 2], 2); At += 4;
			F.P.Add(FVector2D(OX + X, OY + Y));
		}
		Out.Add(MoveTemp(F));
	}
}

TArray<FVector2D> ATMRealWorld::GetSampleRoadWorld() const
{
	TArray<FVector2D> Out;
	const FVector2D Off(GetActorLocation().X, GetActorLocation().Y);
	for (const FVector2D& P : SampleRoadLocal) { Out.Add(P + Off); }
	return Out;
}

bool ATMRealWorld::GetSampleBuildingWorld(int32 Nth, FVector2D& OutWorld)
{
	if (!bFileMode || !DirectoryOrder.IsValidIndex(Nth)) { return false; }
	TArray<FFootprint> L; ReadCell(DirectoryOrder[Nth], L);
	if (L.IsEmpty()) { return false; }
	const FVector2D Local = InteriorPoint(L[0].P);
	OutWorld = Local + FVector2D(GetActorLocation().X, GetActorLocation().Y);
	return true;
}

void ATMRealWorld::BeginPlay()
{
	Super::BeginPlay();
	Build();
	if (bBuilt)
	{
		const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
		EnsureLoadedAround(Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector, 60000.f);   // the surroundings are solid from the first frame
	}
}

// ------------------------------------------------------------------ geometry builders
void ATMRealWorld::AddRibbon(const TArray<FVector2D>& Pts, float Width, float Z, int32 Section)
{
	FBuf& B = FlatBuf.FindOrAdd(Section);
	const float H = Width * 0.5f;
	auto Quad = [&](FVector A, FVector Bv, FVector C, FVector D)
	{
		const int32 Base = B.V.Num();
		B.V.Add(A); B.V.Add(Bv); B.V.Add(C); B.V.Add(D);
		for (int32 i = 0; i < 4; ++i) { B.N.Add(FVector::UpVector); B.UV.Add(FVector2D::ZeroVector); }
		// (the opposite order to AddPolygon's: this corner order is the one that faces up in the X-east / Y-south frame)
		if (bFlipWinding) { B.I.Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 }); }
		else { B.I.Append({ Base, Base + 2, Base + 1, Base, Base + 3, Base + 2 }); }
	};
	for (int32 i = 0; i + 1 < Pts.Num(); ++i)
	{
		const FVector2D Dir = (Pts[i + 1] - Pts[i]);
		const float L = Dir.Size();
		if (L < 1.f) { continue; }
		const FVector2D N(-Dir.Y / L * H, Dir.X / L * H);
		Quad(FVector(Pts[i] - N, Z), FVector(Pts[i + 1] - N, Z), FVector(Pts[i + 1] + N, Z), FVector(Pts[i] + N, Z));
		++SegmentCount;
	}
	// Round the joints with small octagons so bends do not show wedge gaps.
	for (int32 i = 1; i + 1 < Pts.Num(); ++i)
	{
		const int32 Base = B.V.Num();
		B.V.Add(FVector(Pts[i], Z)); B.N.Add(FVector::UpVector); B.UV.Add(FVector2D::ZeroVector);
		for (int32 k = 0; k < 8; ++k)
		{
			const float A = k * PI * 0.25f;
			B.V.Add(FVector(Pts[i].X + FMath::Cos(A) * H, Pts[i].Y + FMath::Sin(A) * H, Z)); B.N.Add(FVector::UpVector); B.UV.Add(FVector2D::ZeroVector);
		}
		for (int32 k = 0; k < 8; ++k)
		{
			const int32 a = Base + 1 + k, b = Base + 1 + (k + 1) % 8;
			if (bFlipWinding) { B.I.Append({ Base, a, b }); } else { B.I.Append({ Base, b, a }); }
		}
	}
}

void ATMRealWorld::AddPolygon(const TArray<FVector2D>& InPoly, float Z, int32 Section)
{
	if (InPoly.Num() < 3) { return; }
	TArray<FVector2D> P = InPoly;
	if (SignedArea(P) < 0.f) { Algo::Reverse(P); }
	TArray<int32> Tri; EarClip(P, Tri);
	FBuf& B = FlatBuf.FindOrAdd(Section);
	const int32 Base = B.V.Num();
	for (const FVector2D& p : P) { B.V.Add(FVector(p, Z)); B.N.Add(FVector::UpVector); B.UV.Add(FVector2D::ZeroVector); }
	for (int32 t = 0; t + 2 < Tri.Num(); t += 3)
	{
		if (!bFlipWinding) { B.I.Append({ Base + Tri[t], Base + Tri[t + 1], Base + Tri[t + 2] }); }
		else { B.I.Append({ Base + Tri[t], Base + Tri[t + 2], Base + Tri[t + 1] }); }
	}
}

void ATMRealWorld::AddPrismTo(TMap<int32, FBuf>& Into, const TArray<FVector2D>& InPoly, float Height, int32 Section, bool bBuilding, float ZBase, float RoofV, FColor Tint)
{
	if (InPoly.Num() < 3) { return; }
	TArray<FVector2D> P = InPoly;
	if (SignedArea(P) < 0.f) { Algo::Reverse(P); }
	FBuf& B = Into.FindOrAdd(Section);
	const float Top = ZBase + Height;
	{
		TArray<int32> Tri; EarClip(P, Tri);
		const int32 Base = B.V.Num();
		for (const FVector2D& p : P) { B.V.Add(FVector(p, Top)); B.N.Add(FVector::UpVector); B.UV.Add(bBuilding ? FVector2D(0.f, RoofV) : FVector2D::ZeroVector); if (bBuilding) { B.C.Add(Tint); } }
		for (int32 t = 0; t + 2 < Tri.Num(); t += 3)
		{
			if (!bFlipWinding) { B.I.Append({ Base + Tri[t], Base + Tri[t + 1], Base + Tri[t + 2] }); }
			else { B.I.Append({ Base + Tri[t], Base + Tri[t + 2], Base + Tri[t + 1] }); }
		}
	}
	for (int32 i = 0; i < P.Num(); ++i)
	{
		const FVector2D a = P[i], b = P[(i + 1) % P.Num()];
		const FVector2D D = b - a; const float L = D.Size(); if (L < 1.f) { continue; }
		const FVector N(D.Y / L, -D.X / L, 0.f);
		const int32 Base = B.V.Num();
		B.V.Add(FVector(a, ZBase)); B.V.Add(FVector(b, ZBase)); B.V.Add(FVector(b, Top)); B.V.Add(FVector(a, Top));
		for (int32 k = 0; k < 4; ++k) { B.N.Add(N); }
		if (bBuilding)
		{
			const float Um = L / 100.f, Vt = Top / 100.f, Vb = ZBase / 100.f;
			if (RoofV < -1.5f) { for (int32 k = 0; k < 4; ++k) { B.UV.Add(FVector2D(0.f, RoofV)); } }   // a tank: one colour all round
			else { B.UV.Add(FVector2D(0.f, Vb)); B.UV.Add(FVector2D(Um, Vb)); B.UV.Add(FVector2D(Um, Vt)); B.UV.Add(FVector2D(0.f, Vt)); }
			for (int32 k = 0; k < 4; ++k) { B.C.Add(Tint); }
		}
		else { for (int32 k = 0; k < 4; ++k) { B.UV.Add(FVector2D::ZeroVector); } }
		if (!bFlipWinding) { B.I.Append({ Base, Base + 2, Base + 1, Base, Base + 3, Base + 2 }); }
		else { B.I.Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 }); }
	}
}

void ATMRealWorld::AddBuildingTo(TMap<int32, FBuf>& Into, const TArray<FVector2D>& InPoly, float Height, int32 Section)
{
	if (InPoly.Num() < 3) { return; }
	// A per-building tint from where it stands, so a street is not one colour: brightness 0.84..1.04 and a slight warm / cool shift.
	const uint32 H = HashCombine(GetTypeHash(FMath::RoundToInt(InPoly[0].X / 7.f)), GetTypeHash(FMath::RoundToInt(InPoly[0].Y / 7.f)));
	const float Br = 0.84f + 0.20f * float(H & 255u) / 255.f;
	const float Warm = (float((H >> 8) & 255u) / 255.f - 0.5f) * 0.12f;
	const FColor Tint(uint8(FMath::Clamp((Br + Warm) * 255.f, 0.f, 255.f)), uint8(FMath::Clamp(Br * 255.f, 0.f, 255.f)), uint8(FMath::Clamp((Br - Warm) * 255.f, 0.f, 255.f)), 255);
	AddPrismTo(Into, InPoly, Height, Section, true, 0.f, -1.f, Tint);

	// Parapet: a 55 cm rim round the roof (outer and inner faces; the v range 0..0.55 of the facade has no windows).
	TArray<FVector2D> P = InPoly;
	if (SignedArea(P) < 0.f) { Algo::Reverse(P); }
	FBuf& B = Into.FindOrAdd(Section);
	for (int32 i = 0; i < P.Num(); ++i)
	{
		const FVector2D a = P[i], b = P[(i + 1) % P.Num()];
		const FVector2D D = b - a; const float L = D.Size(); if (L < 80.f) { continue; }
		const FVector N(D.Y / L, -D.X / L, 0.f);
		const FVector2D In(-N.X * 14.f, -N.Y * 14.f);   // the inner face sits 14 cm inside
		for (int32 Face = 0; Face < 2; ++Face)
		{
			const FVector2D A2 = Face == 0 ? a : a + In, B2 = Face == 0 ? b : b + In;
			const FVector Nv = Face == 0 ? N : -N;
			const int32 Base = B.V.Num();
			B.V.Add(FVector(A2, Height)); B.V.Add(FVector(B2, Height)); B.V.Add(FVector(B2, Height + 55.f)); B.V.Add(FVector(A2, Height + 55.f));
			for (int32 k = 0; k < 4; ++k) { B.N.Add(Nv); B.C.Add(Tint); }
			B.UV.Add(FVector2D(0.f, 0.f)); B.UV.Add(FVector2D(L / 100.f, 0.f)); B.UV.Add(FVector2D(L / 100.f, 0.55f)); B.UV.Add(FVector2D(0.f, 0.55f));
			const bool bFlip = (Face == 0) == bFlipWinding;
			if (!bFlip) { B.I.Append({ Base, Base + 2, Base + 1, Base, Base + 3, Base + 2 }); }
			else { B.I.Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 }); }
		}
		// the top of the rim
		{
			const int32 Base = B.V.Num();
			B.V.Add(FVector(a, Height + 55.f)); B.V.Add(FVector(b, Height + 55.f)); B.V.Add(FVector(b + In, Height + 55.f)); B.V.Add(FVector(a + In, Height + 55.f));
			for (int32 k = 0; k < 4; ++k) { B.N.Add(FVector::UpVector); B.UV.Add(FVector2D(0.f, -1.f)); B.C.Add(Tint); }
			if (!bFlipWinding) { B.I.Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 }); }
			else { B.I.Append({ Base, Base + 2, Base + 1, Base, Base + 3, Base + 2 }); }
		}
	}

	// A black water tank on the roof of about a quarter of the larger buildings (all of them on a roof like this in Tamil Nadu).
	const float Area = FMath::Abs(SignedArea(InPoly));
	if (Area > 600000.f && ((H >> 16) & 3u) == 0u && P.Num() >= 3)
	{
		const FVector2D C = InteriorPoint(P);
		const float Yaw = float((H >> 20) & 255u) / 255.f * 1.5708f;
		const float c = FMath::Cos(Yaw), s = FMath::Sin(Yaw), R = 55.f;
		auto Cr = [&](float lx, float ly) { return FVector2D(C.X + lx * c - ly * s, C.Y + lx * s + ly * c); };
		const TArray<FVector2D> Tank = { Cr(-R, -R), Cr(R, -R), Cr(R, R), Cr(-R, R) };
		AddPrismTo(Into, Tank, 120.f, Section, true, Height + 55.f * 0.f, -2.f, FColor::White);
	}
}

void ATMRealWorld::AddBoxTo(TMap<int32, FBuf>& Into, FVector2D C, float W, float D, float YawDeg, float Height, int32 Section)
{
	const float Y = FMath::DegreesToRadians(YawDeg), c = FMath::Cos(Y), s = FMath::Sin(Y);
	auto Corner = [&](float lx, float ly) { return FVector2D(C.X + lx * c - ly * s, C.Y + lx * s + ly * c); };
	TArray<FVector2D> P = { Corner(-W / 2, -D / 2), Corner(W / 2, -D / 2), Corner(W / 2, D / 2), Corner(-W / 2, D / 2) };
	AddPrismTo(Into, P, Height, Section);
}

void ATMRealWorld::CommitFlat()
{
	for (auto& KV : FlatBuf)
	{
		FBuf& B = KV.Value; if (B.V.IsEmpty()) { continue; }
		Flat->CreateMeshSection(KV.Key, B.V, B.I, B.N, B.UV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	}
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Base) { return; }
	for (int32 s = 0; s < F_Count; ++s)
	{
		// Ground, roads and fields use the CC0 PBR surfaces (tools/make_pbr_materials.py); water and anything missing keep the flat colour.
		const TCHAR* Pbr = (s == F_Road) ? TEXT("Road") : (s == F_Footpath) ? TEXT("Footpath") : (s == F_Farm) ? TEXT("Field") : (s == F_Orchard || s == F_Wood) ? TEXT("Grass") : nullptr;
		UMaterialInterface* PbrMat = Pbr ? LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/PBR/MI_PBR_%s.MI_PBR_%s"), Pbr, Pbr)) : nullptr;
		if (PbrMat) { Flat->SetMaterial(s, PbrMat); continue; }
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
		M->SetVectorParameterValue(TEXT("Color"), FlatColor(s));
		Flat->SetMaterial(s, M);
	}
	// Buildings use M_Building (windows, stains, roofs; made by tools/make_building_material.py); the flat-colour material is the fallback.
	UMaterialInterface* BuildingBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/Town/M_Building.M_Building"));
	for (int32 s = 0; s < SolidSections; ++s)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(BuildingBase ? BuildingBase : Base, this);
		if (BuildingBase)
		{
			const FLinearColor W = SolidColor(s);
			// the pastel class colours are toned down (they are walls, not sweets) and the roof is a cool concrete grey
			M->SetVectorParameterValue(TEXT("WallCol"), FLinearColor(FMath::Lerp(W.R, 0.62f, 0.35f), FMath::Lerp(W.G, 0.60f, 0.35f), FMath::Lerp(W.B, 0.56f, 0.35f)));
			M->SetVectorParameterValue(TEXT("RoofCol"), FLinearColor(0.38f, 0.37f, 0.35f));
		}
		else { M->SetVectorParameterValue(TEXT("Color"), SolidColor(s)); }
		SolidMaterials.Add(M);
	}
}

// ------------------------------------------------------------------ building streaming
void ATMRealWorld::LoadCell(FIntPoint Cell)
{
	if (Loaded.Contains(Cell)) { return; }
	TMap<int32, FBuf> Buf;
	int32 Count = 0;
	if (bFileMode)
	{
		TArray<FFootprint> L; ReadCell(Cell, L);
		if (L.IsEmpty()) { return; }
		for (const FFootprint& F : L) { AddBuildingTo(Buf, F.P, F.Height, F.Cls); }
		Count = L.Num();
	}
	else
	{
		const TArray<int32>* List = CellFootprints.Find(Cell);
		if (!List || List->IsEmpty()) { return; }
		for (int32 Idx : *List) { AddBuildingTo(Buf, Footprints[Idx].P, Footprints[Idx].Height, Footprints[Idx].Cls); }
		Count = List->Num();
	}
	UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(this);
	C->bUseAsyncCooking = false;               // solid at once: a car may be driving towards this cell
	C->bUseComplexAsSimpleCollision = true;
	C->SetCollisionProfileName(FName("BlockAll"));
	C->SetupAttachment(Flat);
	C->RegisterComponent();
	for (auto& KV : Buf)
	{
		FBuf& B = KV.Value; if (B.V.IsEmpty()) { continue; }
		C->CreateMeshSection(KV.Key, B.V, B.I, B.N, B.UV, B.C, TArray<FProcMeshTangent>(), true);
		if (SolidMaterials.IsValidIndex(KV.Key)) { C->SetMaterial(KV.Key, SolidMaterials[KV.Key]); }
	}
	Loaded.Add(Cell, C);
	LoadedCounts.Add(Cell, Count);
	LoadedBuildings += Count;
}

void ATMRealWorld::UnloadCell(FIntPoint Cell)
{
	if (TObjectPtr<UProceduralMeshComponent>* C = Loaded.Find(Cell))
	{
		if (const int32* N = LoadedCounts.Find(Cell)) { LoadedBuildings -= *N; LoadedCounts.Remove(Cell); }
		if (*C) { (*C)->DestroyComponent(); }
		Loaded.Remove(Cell);
	}
}

void ATMRealWorld::EnsureLoadedAround(FVector Where, float Radius)
{
	if (!bBuilt) { return; }
	const FVector2D P(Where.X - GetActorLocation().X, Where.Y - GetActorLocation().Y);   // this city's own frame
	const FIntPoint Lo = CellOf(P - FVector2D(Radius, Radius)), Hi = CellOf(P + FVector2D(Radius, Radius));
	for (int32 cx = Lo.X; cx <= Hi.X; ++cx)
	{
		for (int32 cy = Lo.Y; cy <= Hi.Y; ++cy)
		{
			const FVector2D Centre((cx + 0.5f) * CellSize, (cy + 0.5f) * CellSize);
			if (HasCell(FIntPoint(cx, cy)) && FVector2D::Distance(Centre, P) <= Radius + CellSize * 0.7f) { LoadCell(FIntPoint(cx, cy)); }
		}
	}
}

void ATMRealWorld::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bBuilt) { return; }
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn) { return; }
	const FVector2D P(Pawn->GetActorLocation().X - GetActorLocation().X, Pawn->GetActorLocation().Y - GetActorLocation().Y);   // this city's own frame

	// load the nearest missing cells (a few per tick), unload the ones that are well out of range
	TArray<TPair<float, FIntPoint>> Missing;
	const FIntPoint Lo = CellOf(P - FVector2D(LoadRadius, LoadRadius)), Hi = CellOf(P + FVector2D(LoadRadius, LoadRadius));
	for (int32 cx = Lo.X; cx <= Hi.X; ++cx)
	{
		for (int32 cy = Lo.Y; cy <= Hi.Y; ++cy)
		{
			const FIntPoint Cell(cx, cy);
			if (Loaded.Contains(Cell) || !HasCell(Cell)) { continue; }
			const float D = FVector2D::Distance(FVector2D((cx + 0.5f) * CellSize, (cy + 0.5f) * CellSize), P);
			if (D <= LoadRadius + CellSize * 0.7f) { Missing.Emplace(D, Cell); }
		}
	}
	Missing.Sort([](const TPair<float, FIntPoint>& A, const TPair<float, FIntPoint>& B) { return A.Key < B.Key; });
	for (int32 i = 0; i < FMath::Min(3, Missing.Num()); ++i) { LoadCell(Missing[i].Value); }

	TArray<FIntPoint> Far;
	for (const auto& KV : Loaded)
	{
		const FVector2D Centre((KV.Key.X + 0.5f) * CellSize, (KV.Key.Y + 0.5f) * CellSize);
		if (FVector2D::Distance(Centre, P) > LoadRadius * 1.4f + CellSize) { Far.Add(KV.Key); }
	}
	for (const FIntPoint& C : Far) { UnloadCell(C); }
}

// ------------------------------------------------------------------ building the world from the data file
void ATMRealWorld::Build()
{
	const double T0 = FPlatformTime::Seconds();
	FString Text;
	const FString Path = FPaths::ProjectContentDir() / DataFile;
	TSharedPtr<FJsonObject> Root;
	if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("TM: real-world data missing or invalid: %s"), *Path);
		return;
	}
	TArray<FVector2D> Pts;

	auto Areas = [&](const TCHAR* Key, float Z, int32 Section)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Root->TryGetArrayField(Key, Arr)) { return; }
		for (const TSharedPtr<FJsonValue>& V : *Arr) { if (ReadPts(V, Pts)) { AddPolygon(Pts, Z, Section); ++AreaCount; } }
	};
	Areas(TEXT("wood"), 1.0f, F_Wood);
	Areas(TEXT("orchard"), 1.2f, F_Orchard);
	Areas(TEXT("farm"), 1.4f, F_Farm);
	Areas(TEXT("water"), 1.8f, F_Water);

	const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
	if (Root->TryGetArrayField(TEXT("streams"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject(); if (!O.IsValid()) { continue; }
			if (ReadPts(O->TryGetField(TEXT("p")), Pts)) { AddRibbon(Pts, (float)O->GetNumberField(TEXT("w")), 2.0f, F_Water); }
		}
	}
	if (Root->TryGetArrayField(TEXT("roads"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject(); if (!O.IsValid()) { continue; }
			if (!ReadPts(O->TryGetField(TEXT("p")), Pts)) { continue; }
			const FString Cls = O->GetStringField(TEXT("c"));
			const bool bFoot = Cls == TEXT("footway") || Cls == TEXT("path") || Cls == TEXT("pedestrian");
			AddRibbon(Pts, (float)O->GetNumberField(TEXT("w")), bFoot ? 2.6f : 3.0f, bFoot ? F_Footpath : F_Road);
			if (!bFoot && Pts.Num() >= 30)
			{
				// a long road near the city centre for tests (roads from the map download can start far outside the building area)
				int32 Near = 0; double NearD = TNumericLimits<double>::Max();
				for (int32 i = 0; i < Pts.Num(); ++i) { const double D = Pts[i].Size(); if (D < NearD) { NearD = D; Near = i; } }
				if (NearD < SampleRoadDist && Pts.Num() >= 30)
				{
					SampleRoadDist = NearD;
					SampleRoadLocal.Reset();
					const int32 First = (Near + 30 <= Pts.Num()) ? Near : FMath::Max(0, Pts.Num() - 60);
					for (int32 i = First; i < FMath::Min(Pts.Num(), First + 60); ++i) { SampleRoadLocal.Add(Pts[i]); }
				}
			}
			++RoadCount;
		}
	}

	// building outlines: [class, height, x0, y0, x1, y1, ...]; class 0 = OpenStreetMap, 1..6 = satellite-detected
	auto AddFootprint = [&](int32 Cls, float Height, const TArray<FVector2D>& P)
	{
		if (P.Num() < 3) { return; }
		FFootprint F; F.Cls = FMath::Clamp(Cls, 0, 6); F.Height = Height; F.P = P;
		// Centre = the middle of the largest triangle of the outline, which is always INSIDE it (a plain average can
		// fall outside an L-shaped building).
		TArray<FVector2D> Q = P; if (SignedArea(Q) < 0.f) { Algo::Reverse(Q); }
		TArray<int32> Tri; EarClip(Q, Tri);
		FVector2D Sum = FVector2D::ZeroVector; for (const FVector2D& p : P) { Sum += p; }
		F.Centre = Sum / (double)P.Num();
		double BestArea = 0.0;
		for (int32 t = 0; t + 2 < Tri.Num(); t += 3)
		{
			const FVector2D &A = Q[Tri[t]], &B = Q[Tri[t + 1]], &C = Q[Tri[t + 2]];
			const double Area = FMath::Abs((B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X)) * 0.5;
			if (Area > BestArea) { BestArea = Area; F.Centre = (A + B + C) / 3.0; }
		}
		const int32 Index = Footprints.Add(MoveTemp(F));
		CellFootprints.FindOrAdd(CellOf(Footprints[Index].Centre)).Add(Index);
	};
	FString TmbName;
	if (Root->TryGetStringField(TEXT("footprintsFile"), TmbName) && !TmbName.IsEmpty())
	{
		// binary building file: read the directory now, each square's buildings later when the player comes near
		const FString TmbPath = FPaths::GetPath(Path) / TmbName;
		TmbHandle.Reset(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*TmbPath));
		if (TmbHandle)
		{
			uint8 Head[12];
			if (TmbHandle->Read(Head, 12) && FMemory::Memcmp(Head, "TMB1", 4) == 0)
			{
				uint32 CellCm, NCells; FMemory::Memcpy(&CellCm, Head + 4, 4); FMemory::Memcpy(&NCells, Head + 8, 4);
				TArray<uint8> Dir; Dir.SetNumUninitialized((int32)NCells * 24);
				if (CellCm == (uint32)CellSize && TmbHandle->Read(Dir.GetData(), Dir.Num()))
				{
					for (uint32 i = 0; i < NCells; ++i)
					{
						int32 CX, CY; uint32 Off, Cnt, Len;
						FMemory::Memcpy(&CX, &Dir[i * 24], 4); FMemory::Memcpy(&CY, &Dir[i * 24 + 4], 4);
						FMemory::Memcpy(&Off, &Dir[i * 24 + 8], 4); FMemory::Memcpy(&Cnt, &Dir[i * 24 + 12], 4); FMemory::Memcpy(&Len, &Dir[i * 24 + 16], 4);
						FCellEntry E; E.Offset = Off; E.Count = Cnt; E.Length = Len;
						Directory.Add(FIntPoint(CX, CY), E); DirectoryOrder.Add(FIntPoint(CX, CY));
						FileBuildingCount += (int32)Cnt;
					}
					TmbDataStart = 12 + (int64)NCells * 24;
					bFileMode = true;
				}
			}
			if (!bFileMode) { UE_LOG(LogTemp, Warning, TEXT("TM: building file is not a valid .tmb: %s"), *TmbPath); TmbHandle.Reset(); }
		}
		else { UE_LOG(LogTemp, Warning, TEXT("TM: building file missing: %s"), *TmbPath); }
	}
	else if (Root->TryGetArrayField(TEXT("footprints"), Arr))
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const TArray<TSharedPtr<FJsonValue>>* F = nullptr;
			if (!V->TryGetArray(F) || F->Num() < 8) { continue; }
			TArray<FVector2D> P;
			for (int32 i = 2; i + 1 < F->Num(); i += 2) { P.Add(FVector2D((*F)[i]->AsNumber(), (*F)[i + 1]->AsNumber())); }
			const int32 Cls = (int32)(*F)[0]->AsNumber();
			AddFootprint(Cls, (float)(*F)[1]->AsNumber(), P);
			if (Cls == 0) { ++OsmBuildings; }
		}
	}
	else
	{
		// older data files: OpenStreetMap outlines plus generated filler boxes
		if (Root->TryGetArrayField(TEXT("realBuildings"), Arr)) { for (const TSharedPtr<FJsonValue>& V : *Arr) { if (ReadPts(V, Pts)) { AddFootprint(0, 700.f, Pts); ++OsmBuildings; } } }
		if (Root->TryGetArrayField(TEXT("fillerHouses"), Arr))
		{
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				const TArray<TSharedPtr<FJsonValue>>* H = nullptr;
				if (!V->TryGetArray(H) || H->Num() < 7) { continue; }
				const FVector2D C((*H)[0]->AsNumber(), (*H)[1]->AsNumber());
				const float W = (*H)[2]->AsNumber(), D = (*H)[3]->AsNumber(), Y = FMath::DegreesToRadians((*H)[4]->AsNumber()), c = FMath::Cos(Y), s = FMath::Sin(Y);
				auto Corner = [&](float lx, float ly) { return FVector2D(C.X + lx * c - ly * s, C.Y + lx * s + ly * c); };
				AddFootprint(1 + FMath::Clamp((int32)(*H)[6]->AsNumber(), 0, 5), (*H)[5]->AsNumber(), { Corner(-W / 2, -D / 2), Corner(W / 2, -D / 2), Corner(W / 2, D / 2), Corner(-W / 2, D / 2) });
				++FillerHouses;
			}
		}
	}

	const TSharedPtr<FJsonObject>* AnchorObj = nullptr;
	if (Root->TryGetObjectField(TEXT("anchors"), AnchorObj))
	{
		for (const auto& KV : (*AnchorObj)->Values)
		{
			const TArray<TSharedPtr<FJsonValue>>* XY = nullptr;
			if (KV.Value->TryGetArray(XY) && XY->Num() >= 2)
			{
				const FString AnchorName(KV.Key);
				const FVector2D AnchorPos((*XY)[0]->AsNumber(), (*XY)[1]->AsNumber());
				Anchors.Add(AnchorName, AnchorPos);
			}
		}
	}
	const TSharedPtr<FJsonObject>* RouteObj = nullptr;
	if (Root->TryGetObjectField(TEXT("routes"), RouteObj))
	{
		for (const auto& KV : (*RouteObj)->Values)
		{
			TArray<FVector2D> RoutePts;
			if (ReadPts(KV.Value, RoutePts)) { const FString RouteName(KV.Key); Routes.Add(RouteName, MoveTemp(RoutePts)); }
		}
	}

	CommitFlat();
	bBuilt = true;
	BuildMs = (float)((FPlatformTime::Seconds() - T0) * 1000.0);
	UE_LOG(LogTemp, Display, TEXT("TM: real world %s built in %.0f ms: %d roads (%d segments), %d areas, %d building outlines in %d squares (%s), %d generated filler, streamed in 300 m squares"),
		*CityName, BuildMs, RoadCount, SegmentCount, AreaCount, GetFootprintCount(), GetSquareCount(), bFileMode ? TEXT("binary file") : TEXT("inside the JSON"), FillerHouses);
}
