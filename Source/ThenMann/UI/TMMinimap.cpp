#include "UI/TMMinimap.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "SaveSystem/TMGameStateSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	/** One road or water outline in game centimetres. Kind: 0 minor road, 1 secondary, 2 main road, 3 water. */
	struct FMapLine
	{
		TArray<FVector2f> Pts;
		FBox2f Box = FBox2f(ForceInit);
		uint8 Kind = 0;
	};
	struct FMapTown
	{
		FString File;
		FVector2D Placement = FVector2D::ZeroVector;
		bool bLoaded = false;
	};

	TArray<FMapLine> GLines;
	TArray<FMapTown> GTowns;
	bool GScanned = false;
	constexpr double LoadDistanceCm = 800000.0;   // load a town's roads once the player is within 8 km of its origin

	void AddLine(const TArray<TSharedPtr<FJsonValue>>& Points, const FVector2D& Offset, uint8 Kind)
	{
		FMapLine L; L.Kind = Kind;
		L.Pts.Reserve(Points.Num());
		for (const TSharedPtr<FJsonValue>& V : Points)
		{
			const TArray<TSharedPtr<FJsonValue>>* XY = nullptr;
			if (!V.IsValid() || !V->TryGetArray(XY) || XY->Num() < 2) { continue; }
			const FVector2f P(float((*XY)[0]->AsNumber() + Offset.X), float((*XY)[1]->AsNumber() + Offset.Y));
			L.Pts.Add(P); L.Box += P;
		}
		if (L.Pts.Num() >= 2) { GLines.Add(MoveTemp(L)); }
	}

	void LoadTown(FMapTown& T)
	{
		T.bLoaded = true;
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *T.File)) { return; }
		TSharedPtr<FJsonObject> Obj;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid()) { return; }
		const TArray<TSharedPtr<FJsonValue>>* Roads = nullptr;
		if (Obj->TryGetArrayField(TEXT("roads"), Roads))
		{
			for (const TSharedPtr<FJsonValue>& R : *Roads)
			{
				const TSharedPtr<FJsonObject>* RO = nullptr;
				if (!R.IsValid() || !R->TryGetObject(RO)) { continue; }
				const FString C = (*RO)->GetStringField(TEXT("c"));
				uint8 Kind = 0;
				if (C == TEXT("trunk") || C == TEXT("motorway") || C == TEXT("primary") || C == TEXT("trunk_link") || C == TEXT("primary_link")) { Kind = 2; }
				else if (C == TEXT("secondary") || C == TEXT("tertiary") || C == TEXT("secondary_link") || C == TEXT("tertiary_link")) { Kind = 1; }
				else if (C == TEXT("footway") || C == TEXT("path") || C == TEXT("track") || C == TEXT("pedestrian") || C == TEXT("steps") || C == TEXT("cycleway")) { continue; }
				const TArray<TSharedPtr<FJsonValue>>* P = nullptr;
				if ((*RO)->TryGetArrayField(TEXT("p"), P)) { AddLine(*P, T.Placement, Kind); }
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* Water = nullptr;
		if (Obj->TryGetArrayField(TEXT("water"), Water))
		{
			for (const TSharedPtr<FJsonValue>& W : *Water)
			{
				const TArray<TSharedPtr<FJsonValue>>* P = nullptr;
				if (W.IsValid() && W->TryGetArray(P)) { AddLine(*P, T.Placement, 3); }
			}
		}
	}

	/** Finds the world files once; the towns' "placement" is read with a cheap text search so nothing is parsed until needed. */
	void ScanTowns()
	{
		if (GScanned) { return; }
		GScanned = true;
		const FString Dir = FPaths::ProjectContentDir() / TEXT("World");
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(Dir / TEXT("*.json")), true, false);
		for (const FString& F : Files)
		{
			const bool bTown = F.EndsWith(TEXT("_world.json"));
			const bool bHighway = F.StartsWith(TEXT("highway_"));
			if (!bTown && !bHighway) { continue; }
			FMapTown T; T.File = Dir / F;
			if (bTown)
			{
				FString Text;
				if (!FFileHelper::LoadFileToString(Text, *T.File)) { continue; }
				const int32 At = Text.Find(TEXT("\"placement\""));
				const int32 Open = At == INDEX_NONE ? INDEX_NONE : Text.Find(TEXT("["), ESearchCase::CaseSensitive, ESearchDir::FromStart, At);
				if (Open == INDEX_NONE) { continue; }
				const FString Tail = Text.Mid(Open + 1, 60);
				FString A, B;
				if (!Tail.Split(TEXT(","), &A, &B)) { continue; }
				T.Placement = FVector2D(FCString::Atod(*A), FCString::Atod(*B));
			}
			GTowns.Add(MoveTemp(T));
		}
	}

	/** Loads whatever is near the player: highways always (tiny), towns within 8 km. */
	void EnsureLoaded(const FVector2D& Player)
	{
		ScanTowns();
		for (FMapTown& T : GTowns)
		{
			if (T.bLoaded) { continue; }
			const bool bHighway = FPaths::GetCleanFilename(T.File).StartsWith(TEXT("highway_"));
			if (bHighway || FVector2D::Distance(Player, T.Placement) < LoadDistanceCm) { LoadTown(T); }
		}
	}

	bool LineNear(const FMapLine& L, const FVector2D& C, float R)
	{
		return L.Box.Max.X >= C.X - R && L.Box.Min.X <= C.X + R && L.Box.Max.Y >= C.Y - R && L.Box.Min.Y <= C.Y + R;
	}
}

class SMinimapSlate : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMinimapSlate) {}
		SLATE_ARGUMENT(TWeakObjectPtr<const UTMMinimap>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs) { Owner = InArgs._Owner; }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer,
		const FWidgetStyle& Style, bool bParentEnabled) const override
	{
		const FVector2f Size = G.GetLocalSize();
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(), White, ESlateDrawEffect::None, FLinearColor(0.04f, 0.06f, 0.05f, 0.72f));
		const UTMMinimap* M = Owner.Get();
		FVector2D C; float Yaw = 0.f;
		if (!M || !M->GetCentre(C, Yaw)) { return Layer + 1; }
		EnsureLoaded(C);

		const float Scale = (Size.X * 0.5f) / UTMMinimap::RadiusCm;
		const float Rad = FMath::DegreesToRadians(Yaw);
		const FVector2f Fwd(FMath::Cos(Rad), FMath::Sin(Rad)), Right(-FMath::Sin(Rad), FMath::Cos(Rad));
		const FVector2f Mid = Size * 0.5f;
		auto ToLocal = [&](const FVector2f& P)
		{
			const FVector2f D(P.X - float(C.X), P.Y - float(C.Y));
			return FVector2f(Mid.X + FVector2f::DotProduct(D, Right) * Scale, Mid.Y - FVector2f::DotProduct(D, Fwd) * Scale);
		};

		Out.PushClip(FSlateClippingZone(G));
		static const FLinearColor Colors[4] = { FLinearColor(0.62f, 0.62f, 0.58f, 1.f), FLinearColor(0.82f, 0.80f, 0.70f, 1.f), FLinearColor(1.f, 0.93f, 0.62f, 1.f), FLinearColor(0.25f, 0.5f, 0.85f, 1.f) };
		static const float Thick[4] = { 1.5f, 2.2f, 3.2f, 2.f };
		static const int32 Order[4] = { 3, 0, 1, 2 };   // water first, main roads on top
		const float Cut = UTMMinimap::RadiusCm * 1.45f;  // the square's corner distance, so rotation never clips a visible line early
		for (int32 Pass = 0; Pass < 4; ++Pass)
		{
			const int32 Kind = Order[Pass];
			for (const FMapLine& L : GLines)
			{
				if (L.Kind != Kind || !LineNear(L, C, Cut)) { continue; }
				TArray<FVector2f> Pts; Pts.Reserve(L.Pts.Num());
				for (const FVector2f& P : L.Pts) { Pts.Add(ToLocal(P)); }
				FSlateDrawElement::MakeLines(Out, Layer + 1 + Pass, G.ToPaintGeometry(), Pts, ESlateDrawEffect::None, Colors[Kind], true, Thick[Kind]);
			}
		}

		// Waypoint: yellow diamond, pinned to the edge of the circle when it is further away than the radar reaches.
		FVector2D WP;
		if (M->GetWaypoint(WP))
		{
			FVector2f L = ToLocal(FVector2f(float(WP.X), float(WP.Y)));
			FVector2f Off = L - Mid;
			const float MaxR = Size.X * 0.5f - 12.f;
			if (Off.Size() > MaxR) { Off = Off.GetSafeNormal() * MaxR; }
			const FVector2f Q = Mid + Off;
			TArray<FVector2f> D = { Q + FVector2f(0, -9), Q + FVector2f(7, 0), Q + FVector2f(0, 9), Q + FVector2f(-7, 0), Q + FVector2f(0, -9) };
			FSlateDrawElement::MakeLines(Out, Layer + 6, G.ToPaintGeometry(), D, ESlateDrawEffect::None, FLinearColor(1.f, 0.85f, 0.2f, 1.f), true, 3.5f);
		}

		// The player: arrow pointing up (the radar turns with the camera).
		TArray<FVector2f> A = { Mid + FVector2f(0, -10), Mid + FVector2f(7, 8), Mid + FVector2f(0, 4), Mid + FVector2f(-7, 8), Mid + FVector2f(0, -10) };
		FSlateDrawElement::MakeLines(Out, Layer + 7, G.ToPaintGeometry(), A, ESlateDrawEffect::None, FLinearColor(0.35f, 0.75f, 1.f, 1.f), true, 3.f);
		Out.PopClip();

		TArray<FVector2f> Border = { FVector2f(0, 0), FVector2f(Size.X, 0), Size, FVector2f(0, Size.Y), FVector2f(0, 0) };
		FSlateDrawElement::MakeLines(Out, Layer + 8, G.ToPaintGeometry(), Border, ESlateDrawEffect::None, FLinearColor(0.9f, 0.9f, 0.9f, 0.9f), true, 2.f);
		return Layer + 9;
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(240.f, 240.f); }

private:
	TWeakObjectPtr<const UTMMinimap> Owner;
};

TSharedRef<SWidget> UTMMinimap::RebuildWidget()
{
	Slate = SNew(SMinimapSlate).Owner(this);
	return Slate.ToSharedRef();
}

void UTMMinimap::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Slate.Reset();
}

bool UTMMinimap::GetCentre(FVector2D& OutPos, float& OutYawDeg) const
{
	const APlayerController* PC = GetOwningPlayer();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn) { return false; }
	OutPos = FVector2D(Pawn->GetActorLocation().X, Pawn->GetActorLocation().Y);
	OutYawDeg = PC->GetControlRotation().Yaw;
	return true;
}

bool UTMMinimap::GetWaypoint(FVector2D& OutPos) const
{
	const UGameInstance* GI = GetGameInstance();
	const UTMGameStateSubsystem* State = GI ? GI->GetSubsystem<UTMGameStateSubsystem>() : nullptr;
	if (!State || !State->bHasWaypoint) { return false; }
	OutPos = FVector2D(State->WaypointLocation.X, State->WaypointLocation.Y);
	return true;
}

int32 UTMMinimap::GetLoadedLineCount() const
{
	FVector2D C; float Y;
	if (GetCentre(C, Y)) { EnsureLoaded(C); }
	return GLines.Num();
}

int32 UTMMinimap::GetVisibleLineCount() const
{
	FVector2D C; float Y;
	if (!GetCentre(C, Y)) { return 0; }
	EnsureLoaded(C);
	int32 N = 0;
	for (const FMapLine& L : GLines) { if (LineNear(L, C, RadiusCm)) { ++N; } }
	return N;
}

bool UTMMinimap::IsShowingWaypoint() const
{
	FVector2D P;
	return GetWaypoint(P);
}
