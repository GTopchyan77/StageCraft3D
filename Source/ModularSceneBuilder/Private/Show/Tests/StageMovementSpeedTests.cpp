// Copyright Epic Games, Inc. All Rights Reserved.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Actors/LightingFixtureActor.h"
#include "Data/LightingFixtureData.h"
#include "Data/StageParameterTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Interaction/StageParameterInterface.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Show/ShowControlTypes.h"
#include "Show/StageHeadMotion.h"
#include "Subsystems/StageFixtureMotionSubsystem.h"

namespace StageMovementSpeedTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	bool AxisEquals(const FStageAxisLimits& A, const FStageAxisLimits& B)
	{
		return A.MinDegrees == B.MinDegrees && A.MaxDegrees == B.MaxDegrees && A.MaxSpeedDegPerSec == B.MaxSpeedDegPerSec
			&& A.MaxAccelDegPerSec2 == B.MaxAccelDegPerSec2;
	}

	bool LimitsEqual(const FStageHeadLimits& A, const FStageHeadLimits& B)
	{
		return AxisEquals(A.Pan, B.Pan) && AxisEquals(A.Tilt, B.Tilt);
	}

	struct FScopedWorld
	{
		UWorld* World = nullptr;

		FScopedWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("StageMovementSpeedTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->GetWorldSettings()->NotifyBeginPlay();
		}

		~FScopedWorld()
		{
			World->BeginTearingDown();
			World->EndPlay(EEndPlayReason::Quit);
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}

		ALightingFixtureActor* Spawn(ULightingFixtureData* Data) const
		{
			ALightingFixtureActor* Fixture = World->SpawnActorDeferred<ALightingFixtureActor>(ALightingFixtureActor::StaticClass(), FTransform::Identity);
			Fixture->InitializeFromItemData(Data);
			Fixture->FinishSpawning(FTransform::Identity);
			return Fixture;
		}
	};

	ULightingFixtureData* MakeMover(bool bMovementSpeed)
	{
		ULightingFixtureData* Data = NewObject<ULightingFixtureData>(GetTransientPackage());
		Data->bHasPanTilt = true;
		Data->FixtureKind = EStageFixtureKind::MovingHeadSpot;
		Data->bHasMovementSpeed = bMovementSpeed;
		return Data;
	}

	const FStageParameterDescriptor* FindRow(const TArray<FStageParameterSection>& Sections, const FGameplayTag& Group, const FGameplayTag& Id)
	{
		for (const FStageParameterSection& Section : Sections)
		{
			if (Section.FeatureGroup == Group)
			{
				return Section.Parameters.FindByPredicate([&Id](const FStageParameterDescriptor& Row) { return Row.Id == Id; });
			}
		}
		return nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageMovementSpeedScaleTest, "StageCraft.Show.MovementSpeedScale", StageMovementSpeedTests::Flags)

bool FStageMovementSpeedScaleTest::RunTest(const FString& Parameters)
{
	using namespace StageMovementSpeedTests;
	FStageHeadLimits Limits;
	Limits.Pan = { -270.0, 270.0, 200.0, 600.0 };
	Limits.Tilt = { -135.0, 135.0, 0.0, 0.0 };
	Limits = StageHeadMotion::SanitizeLimits(Limits);

	TestTrue(TEXT("0 keeps the limits"), LimitsEqual(StageHeadMotion::ScaleForMovementSpeed(Limits, 0.0), Limits));

	const FStageHeadLimits Slowest = StageHeadMotion::ScaleForMovementSpeed(Limits, 1.0);
	TestEqual(TEXT("1 scales speed by the slowest factor"), Slowest.Pan.MaxSpeedDegPerSec, 200.0 * StageHeadMotion::SlowestSpeedScale, 1e-12);
	TestEqual(TEXT("... and acceleration by its square"), Slowest.Pan.MaxAccelDegPerSec2, 600.0 * StageHeadMotion::SlowestSpeedScale * StageHeadMotion::SlowestSpeedScale, 1e-12);
	TestTrue(TEXT("Ranges are unchanged"), Slowest.Pan.MinDegrees == -270.0 && Slowest.Pan.MaxDegrees == 270.0 && Slowest.Tilt.MaxDegrees == 135.0);
	TestTrue(TEXT("An axis that snaps keeps snapping"), Slowest.Tilt.MaxSpeedDegPerSec == 0.0 && Slowest.Tilt.MaxAccelDegPerSec2 == 0.0);

	const double Half = FMath::Sqrt(StageHeadMotion::SlowestSpeedScale);
	const FStageHeadLimits Middle = StageHeadMotion::ScaleForMovementSpeed(Limits, 0.5);
	for (const double Distance : { 5.0, 90.0, 540.0 })
	{
		const double Full = StageHeadMotion::GetMoveSeconds(Distance, Limits.Pan);
		TestEqual(FString::Printf(TEXT("A %.0f degree move takes 1 / s as long"), Distance),
			StageHeadMotion::GetMoveSeconds(Distance, Middle.Pan), Full / Half, Full * 1e-9);
	}

	FStageHeadLimits Unlimited = Limits;
	Unlimited.Pan.MaxAccelDegPerSec2 = 0.0;
	const FStageHeadLimits UnlimitedSlow = StageHeadMotion::ScaleForMovementSpeed(Unlimited, 1.0);
	TestTrue(TEXT("Unlimited acceleration stays unlimited"), UnlimitedSlow.Pan.MaxAccelDegPerSec2 == 0.0 && UnlimitedSlow.Pan.MaxSpeedDegPerSec > 0.0);

	TestTrue(TEXT("Above 1 counts as 1"), LimitsEqual(StageHeadMotion::ScaleForMovementSpeed(Limits, 5.0), Slowest));
	TestTrue(TEXT("Below 0 counts as 0"), LimitsEqual(StageHeadMotion::ScaleForMovementSpeed(Limits, -1.0), Limits));
	TestTrue(TEXT("Infinity counts as 0"), LimitsEqual(StageHeadMotion::ScaleForMovementSpeed(Limits, TNumericLimits<double>::Max() * 2.0), Limits));
	TestTrue(TEXT("NaN counts as 0"), LimitsEqual(StageHeadMotion::ScaleForMovementSpeed(Limits, FMath::Sqrt(-1.0)), Limits));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageFixtureMovementSpeedTest, "StageCraft.Show.FixtureMovementSpeed", StageMovementSpeedTests::Flags)

bool FStageFixtureMovementSpeedTest::RunTest(const FString& Parameters)
{
	using namespace StageMovementSpeedTests;
	const FGameplayTag Pan = StageCraftTags::Attribute_Pan;
	const FGameplayTag Tilt = StageCraftTags::Attribute_Tilt;
	const FGameplayTag MSpeed = StageCraftTags::Attribute_MovementSpeed;
	constexpr float Step = 1.f / 60.f;

	ULightingFixtureData* WithChannel = MakeMover(true);
	ULightingFixtureData* WithoutChannel = MakeMover(false);
	TestTrue(TEXT("A fixture with the channel has the attribute"), WithChannel->SupportsAttribute(MSpeed));
	TestFalse(TEXT("A fixture without it does not"), WithoutChannel->SupportsAttribute(MSpeed));
	TestTrue(TEXT("The attribute is listed after tilt"), WithChannel->GetSupportedAttributes().IndexOfByKey(MSpeed) == WithChannel->GetSupportedAttributes().IndexOfByKey(Tilt) + 1);
	TestEqual(TEXT("Its default is full speed"), WithChannel->GetAttributeDefault(MSpeed), 0.f);
	TestTrue(TEXT("It belongs with position palettes"), StagePaletteRules::GetAttributeKind(MSpeed) == EStagePaletteKind::Position);

#if WITH_EDITOR
	WithChannel->GenerateDefaultDMXLayout();
	const int32 TiltChannel = WithChannel->DMXChannels.IndexOfByPredicate([&Tilt](const FStageFixtureDMXChannel& Channel) { return Channel.Attribute == Tilt; });
	TestTrue(TEXT("The default layout puts MSpeed right after tilt"), WithChannel->DMXChannels.IsValidIndex(TiltChannel + 1)
		&& WithChannel->DMXChannels[TiltChannel + 1].Attribute == MSpeed && !WithChannel->DMXChannels[TiltChannel + 1].b16Bit);
	WithoutChannel->GenerateDefaultDMXLayout();
	TestFalse(TEXT("... and only when the fixture has it"), WithoutChannel->DMXChannels.ContainsByPredicate([&MSpeed](const FStageFixtureDMXChannel& Channel) { return Channel.Attribute == MSpeed; }));
#endif

	FScopedWorld Scope;
	UStageFixtureMotionSubsystem* Motion = Scope.World->GetSubsystem<UStageFixtureMotionSubsystem>();
	ALightingFixtureActor* Fast = Scope.Spawn(WithChannel);
	ALightingFixtureActor* Slow = Scope.Spawn(WithChannel);
	ALightingFixtureActor* Plain = Scope.Spawn(WithoutChannel);
	if (!TestNotNull(TEXT("Motion subsystem"), Motion) || !TestNotNull(TEXT("Fast"), Fast) || !TestNotNull(TEXT("Slow"), Slow) || !TestNotNull(TEXT("Plain"), Plain))
	{
		return false;
	}

	TestFalse(TEXT("A fixture without the channel refuses the attribute"), Plain->SetAttribute(MSpeed, 1.f));
	TestTrue(TEXT("Set the slowest movement speed"), Slow->SetAttribute(MSpeed, 1.f));
	TestFalse(TEXT("Changing the speed alone does not move the head"), Slow->IsHeadTravelling());

	const FStageHeadLimits Full = WithChannel->GetHeadLimits();
	const FStageHeadLimits Slowest = StageHeadMotion::ScaleForMovementSpeed(Full, 1.0);
	const double StartPan = Fast->GetAttribute(Pan);
	const double StartTilt = Fast->GetAttribute(Tilt);
	const double TargetPan = StartPan + 90.0;
	FStageHeadState FastModel = StageHeadMotion::MakeAtRest(Full, StartPan, StartTilt);
	FStageHeadState SlowModel = StageHeadMotion::MakeAtRest(Slowest, StartPan, StartTilt);
	StageHeadMotion::SetCommanded(FastModel, Full, TargetPan, StartTilt);
	StageHeadMotion::SetCommanded(SlowModel, Slowest, TargetPan, StartTilt);
	Fast->SetAttribute(Pan, float(TargetPan));
	Slow->SetAttribute(Pan, float(TargetPan));
	Plain->SetAttribute(Pan, float(TargetPan));

	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		Motion->Tick(Step);
		StageHeadMotion::Step(FastModel, Full, Step);
		StageHeadMotion::Step(SlowModel, Slowest, Step);
	}
	TestEqual(TEXT("Movement speed 0 moves at the model's limits"), Fast->GetPhysicalPanTilt().X, FastModel.Pan, 1e-9);
	TestEqual(TEXT("A fixture without the channel moves at the model's limits"), Plain->GetPhysicalPanTilt().X, FastModel.Pan, 1e-9);
	TestEqual(TEXT("Movement speed 1 moves at the slowed limits"), Slow->GetPhysicalPanTilt().X, SlowModel.Pan, 1e-9);
	TestTrue(TEXT("... which is much slower"), Slow->GetPhysicalPanTilt().X - StartPan < 0.05 * (Fast->GetPhysicalPanTilt().X - StartPan));

	TestTrue(TEXT("Slow down mid-move"), Fast->SetAttribute(MSpeed, 1.f));
	StageHeadMotion::ApplyLimits(FastModel, Slowest);
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		Motion->Tick(Step);
		StageHeadMotion::Step(FastModel, Slowest, Step);
	}
	TestEqual(TEXT("The new speed applies to the travel under way"), Fast->GetPhysicalPanTilt().X, FastModel.Pan, 1e-9);
	TestTrue(TEXT("... and the head is still travelling"), Fast->IsHeadTravelling());

	TArray<FStageParameterSection> Sections = IStageParameterInterface::Execute_GetParameterSections(Slow);
	const FStageParameterDescriptor* PanSpeed = FindRow(Sections, StageCraftTags::FeatureGroup_Motion, StageCraftTags::Param_Motion_PanSpeed);
	const FStageParameterDescriptor* TiltSpeed = FindRow(Sections, StageCraftTags::FeatureGroup_Motion, StageCraftTags::Param_Motion_TiltSpeed);
	const FStageParameterDescriptor* SpeedRow = FindRow(Sections, StageCraftTags::FeatureGroup_Motion, MSpeed);
	TestTrue(TEXT("The Motion section shows the pan speed"), PanSpeed && PanSpeed->bReadOnly && PanSpeed->Value.Float == Full.Pan.MaxSpeedDegPerSec);
	TestTrue(TEXT("... and the tilt speed"), TiltSpeed && TiltSpeed->bReadOnly && TiltSpeed->Value.Float == Full.Tilt.MaxSpeedDegPerSec);
	TestTrue(TEXT("... and the movement speed row"), SpeedRow && !SpeedRow->bReadOnly && SpeedRow->Value.Float == 1.0);
	FStageParameterValue Ignored;
	TestTrue(TEXT("The speeds read back"), IStageParameterInterface::Execute_GetParameterValue(Slow, StageCraftTags::Param_Motion_PanSpeed, Ignored));
	TestFalse(TEXT("The speeds are never written"), IStageParameterInterface::Execute_SetParameterValue(Slow, StageCraftTags::Param_Motion_PanSpeed, FStageParameterValue::MakeFloat(10.0)));

	Sections = IStageParameterInterface::Execute_GetParameterSections(Plain);
	TestNotNull(TEXT("A fixture without the channel still shows its speeds"), FindRow(Sections, StageCraftTags::FeatureGroup_Motion, StageCraftTags::Param_Motion_PanSpeed));
	TestNull(TEXT("... but no movement speed row"), FindRow(Sections, StageCraftTags::FeatureGroup_Motion, MSpeed));
	return true;
}

#endif
