#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"
#include "Show/StageHeadMotion.h"

#include <limits>

namespace StageHeadMotionTests
{
	constexpr double Nan = std::numeric_limits<double>::quiet_NaN();
	constexpr double Epsilon = 1e-9;

	FStageAxisLimits MakeAxis(double Min, double Max, double Speed, double Accel)
	{
		FStageAxisLimits Axis;
		Axis.MinDegrees = Min;
		Axis.MaxDegrees = Max;
		Axis.MaxSpeedDegPerSec = Speed;
		Axis.MaxAccelDegPerSec2 = Accel;
		return Axis;
	}

	FStageHeadLimits MakeHead(double PanSpeed = 180.0, double PanAccel = 360.0, double TiltSpeed = 120.0, double TiltAccel = 240.0)
	{
		return { MakeAxis(-270.0, 270.0, PanSpeed, PanAccel), MakeAxis(-135.0, 135.0, TiltSpeed, TiltAccel) };
	}

	struct FRunResult
	{
		bool bSettled = false;
		double Seconds = 0.0;
		int32 Steps = 0;
		double MaxPanBeyondTarget = 0.0;
		double MaxTiltBeyondTarget = 0.0;
		double MaxPanSpeed = 0.0;
		double MaxTiltSpeed = 0.0;
		double MaxPanAccelRatio = 0.0;
		double MaxTiltAccelRatio = 0.0;
		bool bLeftRange = false;
		bool bPanReversed = false;
	};

	template <typename TDeltaSource>
	FRunResult Run(FStageHeadState& State, const FStageHeadLimits& Limits, TDeltaSource&& NextDelta, int32 MaxSteps = 100000)
	{
		FRunResult Result;
		const double PanStart = State.Pan;
		const double TiltStart = State.Tilt;
		const double PanDirection = State.CommandedPan >= PanStart ? 1.0 : -1.0;
		const double TiltDirection = State.CommandedTilt >= TiltStart ? 1.0 : -1.0;
		while (!StageHeadMotion::IsSettled(State) && Result.Steps < MaxSteps)
		{
			const double Delta = NextDelta();
			const double Dt = StageHeadMotion::ClampDeltaSeconds(Delta);
			const FStageHeadState Before = State;
			StageHeadMotion::Step(State, Limits, Delta);
			++Result.Steps;
			Result.Seconds += Dt;
			Result.MaxPanBeyondTarget = FMath::Max(Result.MaxPanBeyondTarget, (State.Pan - State.CommandedPan) * PanDirection);
			Result.MaxTiltBeyondTarget = FMath::Max(Result.MaxTiltBeyondTarget, (State.Tilt - State.CommandedTilt) * TiltDirection);
			Result.MaxPanSpeed = FMath::Max(Result.MaxPanSpeed, FMath::Abs(State.PanVelocity));
			Result.MaxTiltSpeed = FMath::Max(Result.MaxTiltSpeed, FMath::Abs(State.TiltVelocity));
			if (Dt > 0.0)
			{
				const bool bPanArrived = State.Pan == State.CommandedPan && State.PanVelocity == 0.0;
				const bool bTiltArrived = State.Tilt == State.CommandedTilt && State.TiltVelocity == 0.0;
				if (!bPanArrived && Limits.Pan.MaxAccelDegPerSec2 > 0.0)
				{
					Result.MaxPanAccelRatio = FMath::Max(Result.MaxPanAccelRatio,
						FMath::Abs(State.PanVelocity - Before.PanVelocity) / (Limits.Pan.MaxAccelDegPerSec2 * Dt));
				}
				if (!bTiltArrived && Limits.Tilt.MaxAccelDegPerSec2 > 0.0)
				{
					Result.MaxTiltAccelRatio = FMath::Max(Result.MaxTiltAccelRatio,
						FMath::Abs(State.TiltVelocity - Before.TiltVelocity) / (Limits.Tilt.MaxAccelDegPerSec2 * Dt));
				}
			}
			if ((State.Pan - Before.Pan) * PanDirection < -Epsilon)
			{
				Result.bPanReversed = true;
			}
			if (State.Pan < Limits.Pan.MinDegrees || State.Pan > Limits.Pan.MaxDegrees || State.Tilt < Limits.Tilt.MinDegrees || State.Tilt > Limits.Tilt.MaxDegrees)
			{
				Result.bLeftRange = true;
			}
		}
		Result.bSettled = StageHeadMotion::IsSettled(State);
		return Result;
	}

	auto FixedDelta(double Seconds)
	{
		return [Seconds]() { return Seconds; };
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStageHeadMotionTest, "StageCraft.Show.HeadMotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FStageHeadMotionTest::RunTest(const FString& Parameters)
{
	using namespace StageHeadMotionTests;

	{
		const FStageAxisLimits Safe = StageHeadMotion::SanitizeAxisLimits(MakeAxis(90.0, -90.0, -10.0, Nan));
		TestEqual(TEXT("sanitize: reversed range put in order (min)"), Safe.MinDegrees, -90.0);
		TestEqual(TEXT("sanitize: reversed range put in order (max)"), Safe.MaxDegrees, 90.0);
		TestEqual(TEXT("sanitize: negative speed is no motor"), Safe.MaxSpeedDegPerSec, 0.0);
		TestEqual(TEXT("sanitize: non-finite accel is unlimited"), Safe.MaxAccelDegPerSec2, 0.0);
		const FStageAxisLimits NanRange = StageHeadMotion::SanitizeAxisLimits(MakeAxis(Nan, 45.0, Nan, 10.0));
		TestEqual(TEXT("sanitize: non-finite min is 0"), NanRange.MinDegrees, 0.0);
		TestEqual(TEXT("sanitize: non-finite speed is no motor"), NanRange.MaxSpeedDegPerSec, 0.0);
	}

	{
		TestEqual(TEXT("dt: non-finite"), StageHeadMotion::ClampDeltaSeconds(Nan), 0.0);
		TestEqual(TEXT("dt: negative"), StageHeadMotion::ClampDeltaSeconds(-0.5), 0.0);
		TestEqual(TEXT("dt: zero"), StageHeadMotion::ClampDeltaSeconds(0.0), 0.0);
		TestEqual(TEXT("dt: normal frame kept"), StageHeadMotion::ClampDeltaSeconds(1.0 / 60.0), 1.0 / 60.0);
		TestEqual(TEXT("dt: spike clamped"), StageHeadMotion::ClampDeltaSeconds(5.0), StageHeadMotion::MaxStepSeconds);
	}

	{
		const FStageHeadLimits Limits = MakeHead();
		const FStageHeadState Rest = StageHeadMotion::MakeAtRest(Limits, 400.0, Nan);
		TestEqual(TEXT("at rest: pan clamped to range"), Rest.Pan, 270.0);
		TestEqual(TEXT("at rest: commanded pan equals pan"), Rest.CommandedPan, 270.0);
		TestEqual(TEXT("at rest: non-finite tilt takes 0"), Rest.Tilt, 0.0);
		TestTrue(TEXT("at rest: settled"), StageHeadMotion::IsSettled(Rest));
		TestTrue(TEXT("at rest: phase"), StageHeadMotion::GetPhase(Rest) == EStageHeadMotionPhase::Settled);
		const FStageHeadState Narrow = StageHeadMotion::MakeAtRest({ MakeAxis(10.0, 20.0, 1.0, 1.0), MakeAxis(-20.0, -10.0, 1.0, 1.0) }, Nan, Nan);
		TestEqual(TEXT("at rest: non-finite pan takes the range value nearest 0"), Narrow.Pan, 10.0);
		TestEqual(TEXT("at rest: non-finite tilt takes the range value nearest 0"), Narrow.Tilt, -10.0);
	}

	{
		const FStageHeadLimits NoMotor = MakeHead(0.0, 0.0, 0.0, 0.0);
		FStageHeadState State = StageHeadMotion::MakeAtRest(NoMotor, 0.0, 0.0);
		TestTrue(TEXT("no motor: command changes the state"), StageHeadMotion::SetCommanded(State, NoMotor, 200.0, -100.0));
		TestEqual(TEXT("no motor: pan snaps"), State.Pan, 200.0);
		TestEqual(TEXT("no motor: tilt snaps"), State.Tilt, -100.0);
		TestTrue(TEXT("no motor: settled at once"), StageHeadMotion::IsSettled(State));
		TestFalse(TEXT("no motor: stepping changes nothing"), StageHeadMotion::Step(State, NoMotor, 1.0 / 60.0));
		TestFalse(TEXT("no motor: the same command changes nothing"), StageHeadMotion::SetCommanded(State, NoMotor, 200.0, -100.0));
	}

	{
		const FStageHeadLimits Limits = MakeHead();
		TestEqual(TEXT("move time: trapezoid (180 deg at 180 deg/s, 360 deg/s2)"), StageHeadMotion::GetMoveSeconds(180.0, Limits.Pan), 1.5);
		TestTrue(TEXT("move time: triangle (10 deg)"), FMath::IsNearlyEqual(StageHeadMotion::GetMoveSeconds(10.0, Limits.Pan), 2.0 * FMath::Sqrt(10.0 / 360.0), 1e-12));
		TestEqual(TEXT("move time: sign ignored"), StageHeadMotion::GetMoveSeconds(-180.0, Limits.Pan), 1.5);
		TestEqual(TEXT("move time: no motor"), StageHeadMotion::GetMoveSeconds(180.0, MakeAxis(-270.0, 270.0, 0.0, 360.0)), 0.0);
		TestEqual(TEXT("move time: unlimited accel"), StageHeadMotion::GetMoveSeconds(90.0, MakeAxis(-270.0, 270.0, 180.0, 0.0)), 0.5);
		TestEqual(TEXT("move time: no distance"), StageHeadMotion::GetMoveSeconds(0.0, Limits.Pan), 0.0);
	}

	const double FrameRates[] = { 24.0, 30.0, 60.0, 144.0, 240.0 };
	const double Distances[] = { 0.5, 10.0, 90.0, 180.0, 540.0 };
	for (const double Fps : FrameRates)
	{
		for (const double Distance : Distances)
		{
			const FStageHeadLimits Limits = MakeHead();
			FStageHeadState State = StageHeadMotion::MakeAtRest(Limits, -270.0, 0.0);
			StageHeadMotion::SetCommanded(State, Limits, -270.0 + Distance, 0.0);
			TestTrue(*FString::Printf(TEXT("%.0f fps, %.1f deg: travelling after a command"), Fps, Distance), StageHeadMotion::GetPhase(State) == EStageHeadMotionPhase::Travelling);
			const FRunResult Result = Run(State, Limits, FixedDelta(1.0 / Fps));
			const FString Case = FString::Printf(TEXT("%.0f fps, %.1f deg"), Fps, Distance);
			TestTrue(*(Case + TEXT(": settles")), Result.bSettled);
			TestEqual(*(Case + TEXT(": arrives exactly")), State.Pan, -270.0 + Distance);
			TestEqual(*(Case + TEXT(": velocity zero on arrival")), State.PanVelocity, 0.0);
			TestTrue(*(Case + TEXT(": never passes the target")), Result.MaxPanBeyondTarget <= 0.0);
			TestFalse(*(Case + TEXT(": never turns back")), Result.bPanReversed);
			TestTrue(*(Case + TEXT(": speed limit")), Result.MaxPanSpeed <= Limits.Pan.MaxSpeedDegPerSec + Epsilon);
			TestTrue(*(Case + TEXT(": acceleration limit")), Result.MaxPanAccelRatio <= 1.0 + 1e-6);
			TestFalse(*(Case + TEXT(": stays in range")), Result.bLeftRange);
			const double Expected = StageHeadMotion::GetMoveSeconds(Distance, Limits.Pan);
			TestTrue(*FString::Printf(TEXT("%s: arrival %.4f s within a frame of %.4f s"), *Case, Result.Seconds, Expected),
				Result.Seconds >= Expected - Epsilon && Result.Seconds <= Expected + 1.0 / Fps + Epsilon);
		}
	}

	{
		const FStageHeadLimits Limits = MakeHead();
		FRandomStream Random(1138);
		for (int32 Trial = 0; Trial < 20; ++Trial)
		{
			const double From = Random.FRandRange(-270.0, 270.0);
			const double To = Random.FRandRange(-270.0, 270.0);
			FStageHeadState State = StageHeadMotion::MakeAtRest(Limits, From, 0.0);
			StageHeadMotion::SetCommanded(State, Limits, To, Random.FRandRange(-135.0, 135.0));
			const FRunResult Result = Run(State, Limits, [&Random]() { return Random.FRandRange(1.0 / 240.0, 1.0 / 20.0); });
			const FString Case = FString::Printf(TEXT("variable frames, trial %d (%.2f to %.2f)"), Trial, From, To);
			TestTrue(*(Case + TEXT(": settles")), Result.bSettled);
			TestTrue(*(Case + TEXT(": pan never past the target")), Result.MaxPanBeyondTarget <= Epsilon);
			TestTrue(*(Case + TEXT(": tilt never past the target")), Result.MaxTiltBeyondTarget <= Epsilon);
			TestTrue(*(Case + TEXT(": pan acceleration limit")), Result.MaxPanAccelRatio <= 1.0 + 1e-6);
			TestTrue(*(Case + TEXT(": tilt acceleration limit")), Result.MaxTiltAccelRatio <= 1.0 + 1e-6);
			TestTrue(*(Case + TEXT(": tilt speed limit")), Result.MaxTiltSpeed <= Limits.Tilt.MaxSpeedDegPerSec + Epsilon);
			TestFalse(*(Case + TEXT(": stays in range")), Result.bLeftRange);
		}
	}

	{
		const FStageHeadLimits Limits = MakeHead();
		FStageHeadState State = StageHeadMotion::MakeAtRest(Limits, 0.0, 0.0);
		StageHeadMotion::SetCommanded(State, Limits, 180.0, 0.0);
		const double Dt = 1.0 / 60.0;
		for (int32 Frame = 0; Frame < 45; ++Frame)
		{
			StageHeadMotion::Step(State, Limits, Dt);
		}
		const double VelocityBefore = State.PanVelocity;
		TestTrue(TEXT("reversal: moving forward at speed before the new command"), VelocityBefore > 100.0);
		StageHeadMotion::SetCommanded(State, Limits, -90.0, 0.0);
		TestEqual(TEXT("reversal: a command does not move the head by itself"), State.PanVelocity, VelocityBefore);
		StageHeadMotion::Step(State, Limits, Dt);
		TestTrue(TEXT("reversal: brakes instead of snapping"), State.PanVelocity > 0.0 && VelocityBefore - State.PanVelocity <= Limits.Pan.MaxAccelDegPerSec2 * Dt + Epsilon);
		const FRunResult Result = Run(State, Limits, FixedDelta(Dt));
		TestTrue(TEXT("reversal: settles"), Result.bSettled);
		TestEqual(TEXT("reversal: arrives at the new target"), State.Pan, -90.0);
		TestTrue(TEXT("reversal: acceleration limit throughout"), Result.MaxPanAccelRatio <= 1.0 + 1e-6);
	}

	{
		const FStageHeadLimits Limits = MakeHead();
		FStageHeadState State = StageHeadMotion::MakeAtRest(Limits, -200.0, 0.0);
		StageHeadMotion::SetCommanded(State, Limits, 200.0, 0.0);
		const double Dt = 1.0 / 60.0;
		while (State.PanVelocity < Limits.Pan.MaxSpeedDegPerSec)
		{
			StageHeadMotion::Step(State, Limits, Dt);
		}
		const double Target = State.Pan + 1.0;
		StageHeadMotion::SetCommanded(State, Limits, Target, 0.0);
		double Furthest = State.Pan;
		int32 Steps = 0;
		while (!StageHeadMotion::IsSettled(State) && Steps++ < 10000)
		{
			StageHeadMotion::Step(State, Limits, Dt);
			Furthest = FMath::Max(Furthest, State.Pan);
		}
		TestTrue(TEXT("inside braking distance: passes the target, as a motor must"), Furthest > Target + 1.0);
		TestTrue(TEXT("inside braking distance: by no more than its braking distance"), Furthest <= Target + 180.0 * 180.0 / (2.0 * 360.0) + 1.0);
		TestTrue(TEXT("inside braking distance: comes back and settles"), StageHeadMotion::IsSettled(State));
		TestEqual(TEXT("inside braking distance: on the target"), State.Pan, Target);
	}

	{
		const FStageHeadLimits Limits = MakeHead();
		FStageHeadState State = StageHeadMotion::MakeAtRest(Limits, 0.0, 0.0);
		StageHeadMotion::SetCommanded(State, Limits, 1000.0, -1000.0);
		TestEqual(TEXT("range: pan command clamped"), State.CommandedPan, 270.0);
		TestEqual(TEXT("range: tilt command clamped"), State.CommandedTilt, -135.0);
		const FRunResult Result = Run(State, Limits, FixedDelta(1.0 / 60.0));
		TestTrue(TEXT("range: settles on the ends"), Result.bSettled && State.Pan == 270.0 && State.Tilt == -135.0);
		TestFalse(TEXT("range: never leaves it"), Result.bLeftRange);

		State = StageHeadMotion::MakeAtRest(Limits, 269.0, 0.0);
		State.PanVelocity = 180.0;
		StageHeadMotion::SetCommanded(State, Limits, 270.0, 0.0);
		const FRunResult EndStop = Run(State, Limits, FixedDelta(1.0 / 60.0));
		TestTrue(TEXT("end stop: a head that cannot brake in time stops on the range end"), EndStop.bSettled && State.Pan == 270.0);
		TestFalse(TEXT("end stop: never past the end"), EndStop.bLeftRange);

		State = StageHeadMotion::MakeAtRest(Limits, -270.0, 0.0);
		StageHeadMotion::SetCommanded(State, Limits, 270.0, 0.0);
		const FRunResult FullTurn = Run(State, Limits, FixedDelta(1.0 / 60.0));
		TestTrue(TEXT("540 deg: turns the full range"), FullTurn.bSettled && State.Pan == 270.0 && !FullTurn.bPanReversed);
		TestTrue(TEXT("540 deg: takes the full turn's time"), FullTurn.Seconds >= StageHeadMotion::GetMoveSeconds(540.0, Limits.Pan) - 1.0 / 60.0);
	}

	{
		const FStageHeadLimits Limits = MakeHead();
		FStageHeadState State = StageHeadMotion::MakeAtRest(Limits, 0.0, 0.0);
		StageHeadMotion::SetCommanded(State, Limits, 180.0, 90.0);
		const FStageHeadState Before = State;
		TestFalse(TEXT("spike: a non-finite frame does not move"), StageHeadMotion::Step(State, Limits, Nan));
		TestFalse(TEXT("spike: a negative frame does not move"), StageHeadMotion::Step(State, Limits, -1.0));
		TestTrue(TEXT("spike: state unchanged"), State.Pan == Before.Pan && State.PanVelocity == Before.PanVelocity);
		FStageHeadState Clamped = State;
		FStageHeadState Reference = State;
		StageHeadMotion::Step(Clamped, Limits, 5.0);
		StageHeadMotion::Step(Reference, Limits, StageHeadMotion::MaxStepSeconds);
		TestEqual(TEXT("spike: a 5 s frame moves as one MaxStepSeconds frame"), Clamped.Pan, Reference.Pan);
		TestTrue(TEXT("spike: the head moves a little, it does not jump"), Clamped.Pan > 0.0 && Clamped.Pan <= Limits.Pan.MaxSpeedDegPerSec * StageHeadMotion::MaxStepSeconds);
		TestTrue(TEXT("spike: within the acceleration limit"), Clamped.PanVelocity <= Limits.Pan.MaxAccelDegPerSec2 * StageHeadMotion::MaxStepSeconds + Epsilon);
	}

	{
		const FStageHeadLimits Limits = MakeHead();
		FStageHeadState State = StageHeadMotion::MakeAtRest(Limits, 10.0, 20.0);
		TestTrue(TEXT("non-finite command: the finite axis is taken"), StageHeadMotion::SetCommanded(State, Limits, Nan, 40.0));
		TestEqual(TEXT("non-finite command: pan command kept"), State.CommandedPan, 10.0);
		TestEqual(TEXT("non-finite command: tilt command set"), State.CommandedTilt, 40.0);
		TestFalse(TEXT("non-finite command: both non-finite changes nothing"), StageHeadMotion::SetCommanded(State, Limits, Nan, Nan));
	}

	{
		const FStageHeadLimits Limits = { MakeAxis(-270.0, 270.0, 90.0, 0.0), MakeAxis(-135.0, 135.0, 90.0, 0.0) };
		FStageHeadState State = StageHeadMotion::MakeAtRest(Limits, 0.0, 0.0);
		StageHeadMotion::SetCommanded(State, Limits, 45.0, 0.0);
		StageHeadMotion::Step(State, Limits, 0.1);
		TestTrue(TEXT("unlimited accel: full speed from the first frame"), FMath::IsNearlyEqual(State.PanVelocity, 90.0, Epsilon) && FMath::IsNearlyEqual(State.Pan, 9.0, Epsilon));
		const FRunResult Result = Run(State, Limits, FixedDelta(0.1));
		TestTrue(TEXT("unlimited accel: settles exactly"), Result.bSettled && State.Pan == 45.0);
		TestTrue(TEXT("unlimited accel: in the constant-speed time"), FMath::Abs(Result.Seconds + 0.1 - 0.5) <= 0.1 + Epsilon);
	}

	{
		const FStageHeadLimits Limits = MakeHead();
		FStageHeadState State = StageHeadMotion::MakeAtRest(Limits, 0.0, 0.0);
		StageHeadMotion::SetCommanded(State, Limits, 200.0, 100.0);
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			StageHeadMotion::Step(State, Limits, 1.0 / 60.0);
		}
		const double PanReached = State.Pan;
		TestTrue(TEXT("new limits: moving before"), PanReached > 90.0);
		FStageHeadLimits Narrow = Limits;
		Narrow.Pan = MakeAxis(-90.0, 90.0, 180.0, 360.0);
		TestTrue(TEXT("new limits: state changed"), StageHeadMotion::ApplyLimits(State, Narrow));
		TestEqual(TEXT("new limits: position clamped"), State.Pan, 90.0);
		TestEqual(TEXT("new limits: clamped axis stops"), State.PanVelocity, 0.0);
		TestEqual(TEXT("new limits: command clamped"), State.CommandedPan, 90.0);
		TestTrue(TEXT("new limits: the other axis keeps moving"), State.TiltVelocity != 0.0);
		FStageHeadLimits NoTiltMotor = Narrow;
		NoTiltMotor.Tilt.MaxSpeedDegPerSec = 0.0;
		StageHeadMotion::ApplyLimits(State, NoTiltMotor);
		TestTrue(TEXT("new limits: an axis that lost its motor snaps"), State.Tilt == 100.0 && State.TiltVelocity == 0.0);
		TestTrue(TEXT("new limits: now settled"), StageHeadMotion::IsSettled(State));
	}

	{
		const FStageHeadLimits Limits = MakeHead();
		FStageHeadState State = StageHeadMotion::MakeAtRest(Limits, 0.0, 0.0);
		StageHeadMotion::SetCommanded(State, Limits, 100.0, 50.0);
		StageHeadMotion::Step(State, Limits, 1.0 / 60.0);
		TestTrue(TEXT("snap: changes a travelling head"), StageHeadMotion::Snap(State, Limits, -30.0, 30.0));
		TestTrue(TEXT("snap: at rest on the new angles"), StageHeadMotion::IsSettled(State) && State.Pan == -30.0 && State.Tilt == 30.0);
		TestFalse(TEXT("snap: the same snap changes nothing"), StageHeadMotion::Snap(State, Limits, -30.0, 30.0));
		TestFalse(TEXT("settled: stepping changes nothing"), StageHeadMotion::Step(State, Limits, 1.0 / 60.0));
	}

	{
		const FStageHeadLimits Limits = MakeHead();
		FStageHeadState State = StageHeadMotion::MakeAtRest(Limits, 0.0, 0.0);
		StageHeadMotion::SetCommanded(State, Limits, 20.0, 120.0);
		bool bPanSettledFirst = false;
		int32 Steps = 0;
		while (!StageHeadMotion::IsSettled(State) && Steps++ < 10000)
		{
			StageHeadMotion::Step(State, Limits, 1.0 / 60.0);
			if (State.Pan == 20.0 && State.PanVelocity == 0.0 && State.Tilt != 120.0)
			{
				bPanSettledFirst = true;
			}
		}
		TestTrue(TEXT("independent axes: the short pan move ends while the tilt still travels"), bPanSettledFirst);
		TestTrue(TEXT("independent axes: both arrive"), State.Pan == 20.0 && State.Tilt == 120.0);
	}

	{
		const FStageHeadLimits Limits = MakeHead();
		const auto RunSequence = [&Limits]()
		{
			FRandomStream Random(77);
			FStageHeadState State = StageHeadMotion::MakeAtRest(Limits, 0.0, 0.0);
			for (int32 Frame = 0; Frame < 600; ++Frame)
			{
				if (Frame % 50 == 0)
				{
					StageHeadMotion::SetCommanded(State, Limits, Random.FRandRange(-270.0, 270.0), Random.FRandRange(-135.0, 135.0));
				}
				StageHeadMotion::Step(State, Limits, Random.FRandRange(0.004, 0.05));
			}
			return State;
		};
		const FStageHeadState A = RunSequence();
		const FStageHeadState B = RunSequence();
		TestTrue(TEXT("deterministic: the same steps give the same head, bit for bit"),
			A.Pan == B.Pan && A.Tilt == B.Tilt && A.PanVelocity == B.PanVelocity && A.TiltVelocity == B.TiltVelocity);
	}

	return true;
}

#endif
