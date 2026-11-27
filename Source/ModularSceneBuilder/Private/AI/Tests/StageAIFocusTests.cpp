// Copyright Epic Games, Inc. All Rights Reserved.

// Aiming fixtures already on the stage at the performers (STATE.md #129, Docs/ADR/0016 §8): the English and Armenian words of
// set_fixture's focus_stage control, what it leaves to other commands, the tool's wire field, and StageRigFocus::SolveStageAim for
// a placed fixture at any position and turn. The home-position parameters it writes are covered by StageCraft.History.HomePosition;
// the runner end to end by the -game run.
// Run: Scripts/Tests/RunAutomation.ps1 -Filter StageCraft.AI.FocusStage -NullRHI

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AI/StageAICommandParser.h"
#include "AI/StageAICommandSchema.h"
#include "Data/LightingFixtureData.h"
#include "Misc/AutomationTest.h"
#include "Placement/StageRigFocus.h"
#include "UObject/Package.h"

namespace StageAIFocusTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	/** True when Text reads as set_fixture with only the stage focus. */
	bool IsStageFocus(const TCHAR* Text, FStageAICommand* OutCommand = nullptr)
	{
		const TOptional<FStageAICommand> Command = StageAICommandParser::Parse(Text);
		if (OutCommand && Command.IsSet())
		{
			*OutCommand = *Command;
		}
		return Command.IsSet() && Command->Intent == EStageAIIntent::SetFixture && Command->FixtureSettings.Num() == 1
			&& Command->FixtureSettings[0].Control == EStageAIFixtureControl::FocusStage;
	}

	/** The beam of a fixture at Location turned by Rotation, aimed by PanTilt, points from its pivots at Target. */
	bool BeamHits(const ULightingFixtureData& Fixture, const FVector& Location, const FQuat& Rotation, const FVector2D& PanTilt, const FVector& Target)
	{
		const FVector Pivot = Location + Rotation.RotateVector(Fixture.PanPivotOffset + Fixture.TiltPivotOffset);
		return Rotation.RotateVector(StageRigFocus::BeamDirection(PanTilt.X, PanTilt.Y)).Equals((Target - Pivot).GetSafeNormal(), 1.e-4);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageAIFocusStageTest, "StageCraft.AI.FocusStage", StageAIFocusTests::Flags)

bool FStageAIFocusStageTest::RunTest(const FString& Parameters)
{
	using namespace StageAIFocusTests;

	// The words people use; the stage words are the aim's, never the thing to aim.
	FStageAICommand Command;
	TestTrue(TEXT("'focus the moving heads on the stage'"), IsStageFocus(TEXT("focus the moving heads on the stage"), &Command));
	TestTrue(TEXT("... targets the moving heads, not the stage"), Command.ItemQuery.Contains(TEXT("moving")) && !Command.ItemQuery.Contains(TEXT("stage")));
	TestTrue(TEXT("'point the beams at the performers'"), IsStageFocus(TEXT("point the beams at the performers"), &Command));
	TestTrue(FString::Printf(TEXT("... targets the beams only ('%s')"), *Command.ItemQuery), Command.ItemQuery.Contains(TEXT("beam")) && !Command.ItemQuery.Contains(TEXT("perform")));
	TestTrue(TEXT("'aim them at the stage'"), IsStageFocus(TEXT("aim them at the stage"), &Command));
	TestTrue(TEXT("... targets the fixtures last spoken of"), Command.Target == EStageAITarget::Recent);
	TestTrue(TEXT("'refocus the movers on the band'"), IsStageFocus(TEXT("refocus the movers on the band"), &Command));
	TestFalse(FString::Printf(TEXT("... the band is where, not what ('%s')"), *Command.ItemQuery), Command.ItemQuery.Contains(TEXT("band")));
	TestTrue(TEXT("Armenian 'ուղղիր շարժական գլուխները բեմին'"), IsStageFocus(TEXT("ուղղիր շարժական գլուխները բեմին"), &Command));
	TestTrue(TEXT("... replies in Armenian"), Command.Language == EStageAILanguage::Armenian);

	// What it leaves alone: a question, an aim with no stage, other commands with stage words.
	TestFalse(TEXT("'how do I focus the moving heads on the stage?' is a question"), IsStageFocus(TEXT("how do I focus the moving heads on the stage?")));
	TestFalse(TEXT("'focus the camera' has no stage to aim at"), IsStageFocus(TEXT("focus the camera")));
	const TOptional<FStageAICommand> Add = StageAICommandParser::Parse(TEXT("add 2 moving heads on the stage"));
	TestTrue(TEXT("'add 2 moving heads on the stage' still adds"), Add.IsSet() && Add->Intent == EStageAIIntent::AddFixtures);
	FStageAICommand Both;
	const bool bBoth = StageAICommandParser::Parse(TEXT("point the beams at the stage and dimmer 50%")).IsSet();
	if (TestTrue(TEXT("'point the beams at the stage and dimmer 50%' parses"), bBoth))
	{
		Both = *StageAICommandParser::Parse(TEXT("point the beams at the stage and dimmer 50%"));
		TestEqual(TEXT("... the focus and the dimmer"), Both.FixtureSettings.Num(), 2);
	}

	// The tool's wire field: focus_stage needs no value (each fixture's aim is worked out from where it is).
	FStageAICommand FromTool;
	FText Error;
	TestTrue(TEXT("The tool definition lists focus_stage"), StageAICommandSchema::MakeToolDefinitionJson().Contains(TEXT("focus_stage")));
	TestTrue(TEXT("focus_stage without a value is accepted"), StageAICommandSchema::CommandFromToolInputJson(
		TEXT("{\"intent\":\"set_fixture\",\"item\":\"moving head\",\"fixture_settings\":[{\"control\":\"focus_stage\"}]}"), FromTool, Error));
	TestTrue(TEXT("... as the stage focus with no value"), FromTool.FixtureSettings.Num() == 1
		&& FromTool.FixtureSettings[0].Control == EStageAIFixtureControl::FocusStage && !FromTool.FixtureSettings[0].Value.IsSet());

	// The solver for a placed fixture: hung plain it is exactly the hang's home aim (#127); upright on the floor and turned it still
	// lands on the stage's focus point; nothing without pan / tilt or without a deck.
	ULightingFixtureData* Mover = NewObject<ULightingFixtureData>(GetTransientPackage());
	Mover->FixtureKind = EStageFixtureKind::MovingHeadBeam;
	ULightingFixtureData* Par = NewObject<ULightingFixtureData>(GetTransientPackage());
	Par->FixtureKind = EStageFixtureKind::LEDPar;
	Par->bHasPanTilt = false;
	const FBox Deck(FVector(-1000.0, -800.0, 120.0), FVector(600.0, 800.0, 120.0));

	const FVector Hung(-600.0, -200.0, 700.0);
	const FQuat PlainHang = FRotator(0.0, 0.0, 180.0).Quaternion();
	const TOptional<FVector2D> HungAim = StageRigFocus::SolveStageAim(*Mover, Hung, PlainHang, Deck);
	const StageRigFocus::FHungFocus Hang = StageRigFocus::FocusHungFixture(Mover, Hung, Deck);
	TestTrue(TEXT("Hung plain: the same aim as hanging it now"), HungAim.IsSet() && Hang.HomePanTilt.IsSet() && HungAim->Equals(*Hang.HomePanTilt, 1.e-6));
	TestTrue(TEXT("... onto the performers"), HungAim.IsSet() && BeamHits(*Mover, Hung, PlainHang, *HungAim, FVector(-200.0, -200.0, 270.0)));

	const FVector Floor(-1300.0, 300.0, 0.0);
	const TOptional<FVector2D> FloorAim = StageRigFocus::SolveStageAim(*Mover, Floor, FQuat::Identity, Deck);
	const TOptional<FVector> FloorFocus = FVector(Deck.GetCenter().X, Floor.Y, Deck.Max.Z + StageRigFocus::FocusHeight);
	TestTrue(TEXT("Upright on the floor in front: tilted up at the performers"), FloorAim.IsSet() && FloorFocus.IsSet() && BeamHits(*Mover, Floor, FQuat::Identity, *FloorAim, *FloorFocus));
	AddInfo(FString::Printf(TEXT("Hung plain %s; upright on the floor %s."), HungAim.IsSet() ? *HungAim->ToString() : TEXT("none"), FloorAim.IsSet() ? *FloorAim->ToString() : TEXT("none")));

	const FQuat Turned = FRotator(0.0, 90.0, 180.0).Quaternion();
	const TOptional<FVector2D> TurnedAim = StageRigFocus::SolveStageAim(*Mover, Hung, Turned, Deck);
	TestTrue(TEXT("Hung turned 90 degrees: pan makes up for the turn"), TurnedAim.IsSet() && BeamHits(*Mover, Hung, Turned, *TurnedAim, FVector(-200.0, -200.0, 270.0)));
	TestFalse(TEXT("A par has no pan / tilt to aim with"), StageRigFocus::SolveStageAim(*Par, Hung, PlainHang, Deck).IsSet());
	TestFalse(TEXT("No deck, no aim"), StageRigFocus::SolveStageAim(*Mover, Hung, PlainHang, FBox(ForceInit)).IsSet());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
