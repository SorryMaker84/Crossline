#pragma once

#include <cmath>

// Local design constants in Unreal cm/s and cm/s². No Valve code or game constants.
namespace CrosslineLocomotion
{
    constexpr float RunSpeed=285.f;
    constexpr float WalkSpeed=150.f;
    constexpr float CrouchSpeed=125.f;
    constexpr float GroundAccel=2240.f;
    constexpr float GroundBrake=3400.f;
    constexpr float ReverseBrake=4700.f;
    constexpr float AirSteer=.20f;
    constexpr float JumpSpeed=360.f;
    constexpr float LandingBrake=1500.f;
    constexpr double CaptureSeconds=.12;
    constexpr float DefaultLook=1.f;

    struct Vec
    {
        double X=0,Y=0;
        Vec operator+(Vec B)const{return {X+B.X,Y+B.Y};}
        Vec operator-(Vec B)const{return {X-B.X,Y-B.Y};}
        Vec operator*(double S)const{return {X*S,Y*S};}
        double Dot(Vec B)const{return X*B.X+Y*B.Y;}
        double Length()const{return std::hypot(X,Y);}
        bool IsFinite()const{return std::isfinite(X)&&std::isfinite(Y);}
    };

    inline float StandingSpeed(float StandingCap,bool bSlow)
    {
        return bSlow&&StandingCap>WalkSpeed ? WalkSpeed : StandingCap;
    }

    inline Vec StepGround(Vec Current,Vec Target,double Dt)
    {
        if(!Current.IsFinite())return {};
        if(!Target.IsFinite()||!std::isfinite(Dt)||Dt<=0)return Current;
        Vec Delta=Target-Current;
        double Dist=Delta.Length();
        if(Dist<=1.e-8)return Target;
        const double Desired=Target.Length();
        double Rate=GroundBrake;
        if(Desired>1.e-8)
        {
            Rate=GroundAccel;
            const double Forward=Current.Dot(Target)/Desired;
            if(Forward<0)
            {
                // Split a reversal exactly at zero progress in the newly requested
                // direction. Leftover dt accelerates at the ordinary rate, not the
                // faster brake rate. No boost from tapping opposite at low FPS.
                const double Fraction=-Forward/(Desired-Forward);
                const double BrakeTime=Dist*Fraction/ReverseBrake;
                if(Dt<=BrakeTime)return Current+Delta*(Dt*ReverseBrake/Dist);
                Current=Current+Delta*Fraction;
                Dt-=BrakeTime;
                Delta=Target-Current;
                Dist=Delta.Length();
                if(Dist<=1.e-8)return Target;
            }
        }
        return Rate*Dt>=Dist?Target:Current+Delta*(Rate*Dt/Dist);
    }

    inline float SanitizeLook(float Requested)
    {
        if(!std::isfinite(Requested))return DefaultLook;
        return Requested<.20f?.20f:Requested>3.f?3.f:Requested;
    }
}
