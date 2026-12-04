#include "Show/StageHeadMotion.h"

namespace StageHeadMotionPrivate
{
	constexpr double CurveToleranceDegrees = 1e-9;
	constexpr double SpeedToleranceDegPerSec = 1e-9;
	constexpr double RestPositionToleranceDegrees = 1e-9;
	constexpr double RestVelocityToleranceDegPerSec = 1e-6;
	constexpr int32 MaxSegmentsPerStep = 8;

	struct FSegment
	{
		double Accel = 0.0;
		double Seconds = 0.0;
		bool bEndsOnTarget = false;
	};

	double FiniteOrZero(double Value)
	{
		return FMath::IsFinite(Value) ? Value : 0.0;
	}

	double ClampToRange(double Angle, const FStageAxisLimits& Limits)
	{
		return FMath::Clamp(Angle, Limits.MinDegrees, Limits.MaxDegrees);
	}

	double RestAngle(double Angle, const FStageAxisLimits& Limits)
	{
		return ClampToRange(FMath::IsFinite(Angle) ? Angle : 0.0, Limits);
	}

	bool HasMotor(const FStageAxisLimits& Limits)
	{
		return Limits.MaxSpeedDegPerSec > 0.0;
	}

	bool AreEqual(const FStageHeadState& A, const FStageHeadState& B)
	{
		return A.Pan == B.Pan && A.Tilt == B.Tilt && A.CommandedPan == B.CommandedPan && A.CommandedTilt == B.CommandedTilt
			&& A.PanVelocity == B.PanVelocity && A.TiltVelocity == B.TiltVelocity;
	}

	void CommandAxis(double& Position, double& Velocity, double& Commanded, double NewCommanded, const FStageAxisLimits& Limits)
	{
		if (FMath::IsFinite(NewCommanded))
		{
			Commanded = ClampToRange(NewCommanded, Limits);
		}
		if (!HasMotor(Limits))
		{
			Position = Commanded;
			Velocity = 0.0;
		}
	}

	void LimitAxis(double& Position, double& Velocity, double& Commanded, const FStageAxisLimits& Limits)
	{
		Commanded = RestAngle(Commanded, Limits);
		if (!FMath::IsFinite(Velocity))
		{
			Velocity = 0.0;
		}
		const double Clamped = RestAngle(Position, Limits);
		if (Clamped != Position)
		{
			Position = Clamped;
			Velocity = 0.0;
		}
		if (!HasMotor(Limits))
		{
			Position = Commanded;
			Velocity = 0.0;
		}
	}

	FSegment PlanSegment(double Remaining, double Toward, const FStageAxisLimits& Limits)
	{
		const double Speed = Limits.MaxSpeedDegPerSec;
		const double Accel = Limits.MaxAccelDegPerSec2;
		if (Toward < 0.0)
		{
			return { Accel, -Toward / Accel, false };
		}
		const double BrakeDistance = Toward * Toward / (2.0 * Accel);
		if (BrakeDistance > Remaining + CurveToleranceDegrees)
		{
			return { -Accel, Toward / Accel, false };
		}
		if (BrakeDistance >= Remaining - CurveToleranceDegrees)
		{
			return { -Accel, Toward / Accel, true };
		}
		if (Toward > Speed + SpeedToleranceDegPerSec)
		{
			return { -Accel, (Toward - Speed) / Accel, false };
		}
		const double PeakSpeed = FMath::Sqrt(0.5 * Toward * Toward + Accel * Remaining);
		if (PeakSpeed <= Speed)
		{
			return { Accel, FMath::Max(0.0, (PeakSpeed - Toward) / Accel), false };
		}
		if (Toward < Speed - SpeedToleranceDegPerSec)
		{
			return { Accel, (Speed - Toward) / Accel, false };
		}
		return { 0.0, FMath::Max(0.0, (Remaining - Speed * Speed / (2.0 * Accel)) / Speed), false };
	}

	bool StepAxis(double& Position, double& Velocity, double Target, const FStageAxisLimits& Limits, double DeltaSeconds)
	{
		if (Position == Target && Velocity == 0.0)
		{
			return false;
		}
		const double StartPosition = Position;
		const double Speed = Limits.MaxSpeedDegPerSec;
		if (!HasMotor(Limits))
		{
			Position = Target;
			Velocity = 0.0;
			return Position != StartPosition;
		}

		double TimeLeft = DeltaSeconds;
		for (int32 Segment = 0; Segment < MaxSegmentsPerStep && TimeLeft > 0.0; ++Segment)
		{
			const double Offset = Target - Position;
			if (FMath::Abs(Offset) <= RestPositionToleranceDegrees && FMath::Abs(Velocity) <= RestVelocityToleranceDegPerSec)
			{
				Position = Target;
				Velocity = 0.0;
				break;
			}
			const double Direction = Offset > 0.0 ? 1.0 : (Offset < 0.0 ? -1.0 : (Velocity > 0.0 ? -1.0 : 1.0));
			const double Remaining = Offset * Direction;
			const double Toward = Velocity * Direction;

			if (Limits.MaxAccelDegPerSec2 <= 0.0)
			{
				if (Remaining <= Speed * TimeLeft)
				{
					Position = Target;
					Velocity = 0.0;
				}
				else
				{
					Position += Direction * Speed * TimeLeft;
					Velocity = Direction * Speed;
				}
				break;
			}

			const FSegment Plan = PlanSegment(Remaining, Toward, Limits);
			if (Plan.bEndsOnTarget && Plan.Seconds <= TimeLeft)
			{
				Position = Target;
				Velocity = 0.0;
				break;
			}
			const double Seconds = FMath::Min(TimeLeft, Plan.Seconds);
			Position += Direction * (Toward * Seconds + 0.5 * Plan.Accel * Seconds * Seconds);
			Velocity = Direction * (Toward + Plan.Accel * Seconds);
			TimeLeft -= Seconds;

			if (Position < Limits.MinDegrees || Position > Limits.MaxDegrees)
			{
				Position = ClampToRange(Position, Limits);
				Velocity = 0.0;
			}
		}
		return Position != StartPosition;
	}
}

FStageAxisLimits StageHeadMotion::SanitizeAxisLimits(const FStageAxisLimits& Limits)
{
	using namespace StageHeadMotionPrivate;
	FStageAxisLimits Result;
	Result.MinDegrees = FiniteOrZero(Limits.MinDegrees);
	Result.MaxDegrees = FiniteOrZero(Limits.MaxDegrees);
	if (Result.MinDegrees > Result.MaxDegrees)
	{
		Swap(Result.MinDegrees, Result.MaxDegrees);
	}
	Result.MaxSpeedDegPerSec = FMath::Max(0.0, FiniteOrZero(Limits.MaxSpeedDegPerSec));
	Result.MaxAccelDegPerSec2 = FMath::Max(0.0, FiniteOrZero(Limits.MaxAccelDegPerSec2));
	return Result;
}

FStageHeadLimits StageHeadMotion::SanitizeLimits(const FStageHeadLimits& Limits)
{
	return { SanitizeAxisLimits(Limits.Pan), SanitizeAxisLimits(Limits.Tilt) };
}

double StageHeadMotion::ClampDeltaSeconds(double DeltaSeconds)
{
	return FMath::IsFinite(DeltaSeconds) && DeltaSeconds > 0.0 ? FMath::Min(DeltaSeconds, MaxStepSeconds) : 0.0;
}

FStageHeadState StageHeadMotion::MakeAtRest(const FStageHeadLimits& Limits, double Pan, double Tilt)
{
	using namespace StageHeadMotionPrivate;
	const FStageHeadLimits Safe = SanitizeLimits(Limits);
	FStageHeadState State;
	State.Pan = State.CommandedPan = RestAngle(Pan, Safe.Pan);
	State.Tilt = State.CommandedTilt = RestAngle(Tilt, Safe.Tilt);
	return State;
}

bool StageHeadMotion::SetCommanded(FStageHeadState& State, const FStageHeadLimits& Limits, double Pan, double Tilt)
{
	using namespace StageHeadMotionPrivate;
	const FStageHeadLimits Safe = SanitizeLimits(Limits);
	const FStageHeadState Before = State;
	CommandAxis(State.Pan, State.PanVelocity, State.CommandedPan, Pan, Safe.Pan);
	CommandAxis(State.Tilt, State.TiltVelocity, State.CommandedTilt, Tilt, Safe.Tilt);
	return !AreEqual(Before, State);
}

bool StageHeadMotion::Snap(FStageHeadState& State, const FStageHeadLimits& Limits, double Pan, double Tilt)
{
	using namespace StageHeadMotionPrivate;
	const FStageHeadState Snapped = MakeAtRest(Limits, Pan, Tilt);
	const bool bChanged = !AreEqual(State, Snapped);
	State = Snapped;
	return bChanged;
}

bool StageHeadMotion::ApplyLimits(FStageHeadState& State, const FStageHeadLimits& Limits)
{
	using namespace StageHeadMotionPrivate;
	const FStageHeadLimits Safe = SanitizeLimits(Limits);
	const FStageHeadState Before = State;
	LimitAxis(State.Pan, State.PanVelocity, State.CommandedPan, Safe.Pan);
	LimitAxis(State.Tilt, State.TiltVelocity, State.CommandedTilt, Safe.Tilt);
	return !AreEqual(Before, State);
}

bool StageHeadMotion::Step(FStageHeadState& State, const FStageHeadLimits& Limits, double DeltaSeconds)
{
	using namespace StageHeadMotionPrivate;
	const double Dt = ClampDeltaSeconds(DeltaSeconds);
	if (Dt <= 0.0 || IsSettled(State))
	{
		return false;
	}
	const FStageHeadLimits Safe = SanitizeLimits(Limits);
	const bool bPanMoved = StepAxis(State.Pan, State.PanVelocity, State.CommandedPan, Safe.Pan, Dt);
	const bool bTiltMoved = StepAxis(State.Tilt, State.TiltVelocity, State.CommandedTilt, Safe.Tilt, Dt);
	return bPanMoved || bTiltMoved;
}

EStageHeadMotionPhase StageHeadMotion::GetPhase(const FStageHeadState& State)
{
	const bool bAtTarget = State.Pan == State.CommandedPan && State.Tilt == State.CommandedTilt;
	const bool bStill = State.PanVelocity == 0.0 && State.TiltVelocity == 0.0;
	return bAtTarget && bStill ? EStageHeadMotionPhase::Settled : EStageHeadMotionPhase::Travelling;
}

bool StageHeadMotion::IsSettled(const FStageHeadState& State)
{
	return GetPhase(State) == EStageHeadMotionPhase::Settled;
}

double StageHeadMotion::GetMoveSeconds(double DistanceDegrees, const FStageAxisLimits& Limits)
{
	using namespace StageHeadMotionPrivate;
	const FStageAxisLimits Safe = SanitizeAxisLimits(Limits);
	const double Distance = FMath::Abs(FiniteOrZero(DistanceDegrees));
	if (!HasMotor(Safe) || Distance <= 0.0)
	{
		return 0.0;
	}
	const double Speed = Safe.MaxSpeedDegPerSec;
	const double Accel = Safe.MaxAccelDegPerSec2;
	if (Accel <= 0.0)
	{
		return Distance / Speed;
	}
	const double FullSpeedDistance = Speed * Speed / Accel;
	return Distance >= FullSpeedDistance ? Distance / Speed + Speed / Accel : 2.0 * FMath::Sqrt(Distance / Accel);
}

FStageHeadLimits StageHeadMotion::ScaleForMovementSpeed(const FStageHeadLimits& Limits, double MovementSpeed)
{
	const double Scale = FMath::Pow(SlowestSpeedScale, FMath::Clamp(StageHeadMotionPrivate::FiniteOrZero(MovementSpeed), 0.0, 1.0));
	FStageHeadLimits Scaled = SanitizeLimits(Limits);
	for (FStageAxisLimits* Axis : { &Scaled.Pan, &Scaled.Tilt })
	{
		Axis->MaxSpeedDegPerSec *= Scale;
		Axis->MaxAccelDegPerSec2 *= Scale * Scale;
	}
	return Scaled;
}
