#pragma once
#include "CoreMinimal.h"
#include "CrosslineEconomy.h"

// Neutral ground marker: compare player pawn centre and a floor marker separately
// on the horizontal plane and in height (avoid interacting through another storey).
struct FCrossSites
{
    static bool InRange(double DistanceSquaredXY,double Height,double Radius=160.)
    {
        return DistanceSquaredXY>=0. && DistanceSquaredXY<=Radius*Radius && Height>=-135. && Height<=135.;
    }
    // Return the nearest interactable site first, otherwise the nearest existing one.
    // On a tie retain the previous site, so a held action never swaps on equal distances.
    static int32 Select(double A,double AZ,double B,double BZ,int32 Previous)
    {
        if(A<0. && B<0.)return -1;
        if(A<0.)return 1; if(B<0.)return 0;
        const bool RA=InRange(A,AZ),RB=InRange(B,BZ);
        if(RA!=RB)return RA?0:1;
        if(A==B)return Previous==1?1:0;
        return A<B?0:1;
    }
};
