#include "CrosslineCareer.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if CROSSLINE_WITH_LUA
THIRD_PARTY_INCLUDES_START
#include "lua.hpp"
THIRD_PARTY_INCLUDES_END

namespace CrosslineLua
{
    static void Timeout(lua_State* L,lua_Debug*) { luaL_error(L,"rule instruction budget exceeded"); }
    static bool Number(lua_State* L,int Id,const char* Name,int Limit,int32& Value)
    {
        lua_pushstring(L,Name);
        lua_rawget(L,Id);
        const lua_Integer Raw=lua_tointeger(L,-1);
        const bool Ok=lua_isinteger(L,-1) && Raw>=0 && Raw<=Limit;
        lua_pop(L,1);
        if(Ok)Value=int32(Raw);
        return Ok;
    }
    static bool String(lua_State* L,int Id,const char* Name,FString& Value)
    {
        lua_pushstring(L,Name);
        lua_rawget(L,Id);
        const bool Ok=lua_type(L,-1)==LUA_TSTRING && lua_rawlen(L,-1)<=180;
        if(Ok)Value=UTF8_TO_TCHAR(lua_tostring(L,-1));
        lua_pop(L,1);
        return Ok;
    }
    static int Field(lua_State* L,int Id,const char* Name)
    {
        lua_pushstring(L,Name);
        lua_rawget(L,Id);
        return lua_istable(L,-1)?lua_gettop(L):0;
    }
    static void Integer(lua_State* L,int V,const char* K)
    { lua_pushinteger(L,V); lua_setfield(L,-2,K); }
}
#endif

FCrosslineCareer::FCrosslineCareer()
{
#if CROSSLINE_WITH_LUA
    FString Source;
    const FString File=FPaths::ProjectContentDir()/TEXT("Crossline/Scripts/Career.lua");
    if(!FFileHelper::LoadFileToString(Source,*File)){Disable(TEXT("missing_script"));return;}
    VM=luaL_newstate();
    if(!VM){Disable(TEXT("no_vm"));return;}
    // Bundled script only. No package loader, debug, IO, operating system or engine bindings.
    luaL_requiref(VM,LUA_GNAME,luaopen_base,1); lua_pop(VM,1);
    for(const char* Key:{"load","loadfile","dofile","collectgarbage","print","pcall","xpcall","warn"})
    {lua_pushnil(VM);lua_setglobal(VM,Key);}
    luaL_requiref(VM,LUA_TABLIBNAME,luaopen_table,1);lua_pop(VM,1);
    luaL_requiref(VM,LUA_MATHLIBNAME,luaopen_math,1);lua_pop(VM,1);
    FTCHARToUTF8 Code(*Source);
    lua_sethook(VM,CrosslineLua::Timeout,LUA_MASKCOUNT,50000);
    if(luaL_loadbufferx(VM,Code.Get(),Code.Length(),"@Career.lua","t")!=LUA_OK ||
       lua_pcall(VM,0,1,0)!=LUA_OK || !lua_isfunction(VM,-1))
    {Disable(TEXT("invalid_script"));return;}
    FunctionRef=luaL_ref(VM,LUA_REGISTRYINDEX);
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_CAREER script=Career.lua api=%d"),LUA_VERSION_NUM);
#else
    Disable(TEXT("unsupported_platform"));
#endif
}

FCrosslineCareer::~FCrosslineCareer()
{
#if CROSSLINE_WITH_LUA
    if(VM)lua_close(VM);
#endif
}

void FCrosslineCareer::Disable(const TCHAR* Reason)
{
    bReady=false;
    LastUnlock.Reset();
    FString Info;
#if CROSSLINE_WITH_LUA
    if(VM)
    {
        if(lua_type(VM,-1)==LUA_TSTRING)Info=UTF8_TO_TCHAR(lua_tostring(VM,-1));
        lua_close(VM);VM=nullptr;
    }
#endif
    UE_LOG(LogTemp,Warning,TEXT("CROSSLINE_CAREER disabled=%s %s"),Reason,*Info.Left(200));
}

void FCrosslineCareer::Select(bool bSquare,bool bPractice,bool bQuick)
{
    if(!VM)return;
    const FString Key=FString::Printf(TEXT("Career1_%s_%s_%s.dat"),
        bSquare?TEXT("Square"):TEXT("Port"),bPractice?TEXT("Practice"):TEXT("Standard"),
        bQuick?TEXT("Short"):TEXT("Full"));
    const FString Next=FPaths::ProjectSavedDir()/TEXT("SaveGames")/Key;
    if(Profile==Next)return;
    RetryPendingSave();
    Profile=Next;
    LoadProfile();
    if(!Evaluate(false))Disable(TEXT("snapshot"));
}

void FCrosslineCareer::LoadProfile()
{
    Stats={}; bSaved=true; bReadOnly=false;
    IFileManager& Files=IFileManager::Get();
    // Replace may remove the old file before promoting the complete temporary file.
    // Never prefer a leftover temporary file over an existing primary.
    const bool bRecover=!Files.FileExists(*Profile);
    const FString Input=bRecover?Profile+TEXT(".new"):Profile;
    if(!Files.FileExists(*Input))return;
    // Never silently overwrite malformed data or an unknown schema.
    FString Text;
    TArray<FString> Fields;
    int32 Values[4]={};
    bool Ok=Files.FileSize(*Input)<=64 && FFileHelper::LoadFileToString(Text,*Input) && Text.ParseIntoArray(Fields,TEXT("|"),false)==5 && Fields[0]==TEXT("v1");
    for(int32 I=0;I<4 && Ok;++I)
    {
        const FString& S=Fields[I+1];
        Ok=S.Len()<=7 && LexTryParseString(Values[I],*S) && Values[I]>=0 && FString::FromInt(Values[I])==S;
    }
    if(Ok && Values[0]<=3 && Values[1]<=4 && Values[2]<=Values[3] && Values[3]<=1000000)
    {
        if(bRecover)
        {
            bSaved=Files.Move(*Profile,*Input,false,false,false,true);
            bReadOnly=!bSaved;
            UE_LOG(LogTemp,Display,TEXT("CROSSLINE_CAREER recovery=%d file=%s"),bSaved,*FPaths::GetCleanFilename(Profile));
        }
        Stats.Routes=Values[0];Stats.Best=Values[1];Stats.Wins=Values[2];Stats.Played=Values[3];
        return;
    }
    bSaved=false;bReadOnly=true;
    UE_LOG(LogTemp,Warning,TEXT("CROSSLINE_CAREER damaged_save=%s"),*FPaths::GetCleanFilename(Profile));
}

void FCrosslineCareer::StoreProfile()
{
    if(bReadOnly)return;
    const FString Text=FString::Printf(TEXT("v1|%d|%d|%d|%d"),Stats.Routes,Stats.Best,Stats.Wins,Stats.Played);
    const FString Temp=Profile+TEXT(".new");
    IFileManager& Files=IFileManager::Get();
    bSaved=Files.MakeDirectory(*FPaths::GetPath(Profile),true) &&
        FFileHelper::SaveStringToFile(Text,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) &&
        Files.Move(*Profile,*Temp,true,false,false,true);
    if(!bSaved){UE_LOG(LogTemp,Warning,TEXT("CROSSLINE_CAREER save_failed=%s"),*FPaths::GetCleanFilename(Profile));}
}

void FCrosslineCareer::RetryPendingSave()
{
    if(!bSaved && !bReadOnly && !Profile.IsEmpty())StoreProfile();
}

void FCrosslineCareer::BeginMatch()
{
    Stats.Streak=0;LastUnlock.Reset();
}

void FCrosslineCareer::Settle(bool bWon,bool bComplete,int32 Site)
{
    if(!bReady)return;
    const auto Prev=Stats;
    if(!Evaluate(true,bWon,bComplete,Site)){Disable(TEXT("settle"));return;}
    if(!bSaved || Stats.Routes!=Prev.Routes || Stats.Best!=Prev.Best || Stats.Played!=Prev.Played || Stats.Wins!=Prev.Wins)
        StoreProfile();
    UE_LOG(LogTemp,Display,TEXT("CROSSLINE_CAREER settled=%s routes=%d best=%d wins=%d played=%d saved=%d"),
        *FPaths::GetCleanFilename(Profile),Stats.Routes,Stats.Best,Stats.Wins,Stats.Played,bSaved);
}

bool FCrosslineCareer::Evaluate(bool bEvent,bool bWon,bool bComplete,int32 Site)
{
#if CROSSLINE_WITH_LUA
    using namespace CrosslineLua;
    if(!VM)return false;
    lua_settop(VM,0);
    lua_rawgeti(VM,LUA_REGISTRYINDEX,FunctionRef);
    lua_createtable(VM,0,5);
    Integer(VM,Stats.Routes,"routes");Integer(VM,Stats.Streak,"streak");Integer(VM,Stats.Best,"best");
    Integer(VM,Stats.Wins,"wins");Integer(VM,Stats.Played,"played");
    lua_createtable(VM,0,4);
    lua_pushstring(VM,bEvent?"round":"view");lua_setfield(VM,-2,"kind");
    Integer(VM,Site,"site");
    lua_pushboolean(VM,bWon);lua_setfield(VM,-2,"won");
    lua_pushboolean(VM,bComplete);lua_setfield(VM,-2,"finished");
    lua_sethook(VM,Timeout,LUA_MASKCOUNT,50000);
    if(lua_pcall(VM,2,1,0)!=LUA_OK || !lua_istable(VM,1))return false;
    // Read into temporaries. On an incompatible response keep the last good file.
    FStats New;
    FCrosslineBadge Entries[3];
    FString Award;
    const int State=Field(VM,1,"state"),List=Field(VM,1,"cards");
    if(!State || !List || lua_rawlen(VM,List)!=3 || !String(VM,1,"unlock",Award) ||
        !Number(VM,State,"routes",3,New.Routes) || !Number(VM,State,"best",4,New.Best) ||
        !Number(VM,State,"streak",New.Best,New.Streak) || !Number(VM,State,"played",1000000,New.Played) ||
        !Number(VM,State,"wins",New.Played,New.Wins))return false;
    for(int32 I=0;I<3;++I)
    {
        if(lua_rawgeti(VM,List,I+1)!=LUA_TTABLE)return false;
        const int Id=lua_gettop(VM);
        auto& C=Entries[I];
        if(!String(VM,Id,"title",C.Title) || C.Title.IsEmpty() || !String(VM,Id,"hint",C.Hint) ||
           !Number(VM,Id,"goal",1000,C.Goal) || C.Goal==0 || !Number(VM,Id,"count",C.Goal,C.Count))return false;
        lua_pushliteral(VM,"earned");lua_rawget(VM,Id);
        if(!lua_isboolean(VM,-1))return false;
        C.bEarned=lua_toboolean(VM,-1)!=0;
        lua_pop(VM,2);
    }
    Stats=New;LastUnlock=MoveTemp(Award);
    for(int32 I=0;I<3;++I)Cards[I]=MoveTemp(Entries[I]);
    lua_settop(VM,0); bReady=true;
    return true;
#else
    return false;
#endif
}

FString FCrosslineCareer::Summary() const
{
    if(!bReady)return TEXT("挑战暂不可用");
    if(!bSaved)return TEXT("进度未保存");
    return FString::Printf(TEXT("%d 场   %d 胜   ·   最佳 %d 连胜"),Stats.Played,Stats.Wins,Stats.Best);
}

FString FCrosslineCareer::NextGoal() const
{
    if(!bReady || !bSaved)return Summary();
    for(const auto& C:Cards)if(!C.bEarned)
        return FString::Printf(TEXT("%s   /   %s"),*C.Title,*C.Hint);
    return TEXT("本组挑战全部达成");
}

FString FCrosslineCareer::Report() const
{
    if(!LastUnlock.IsEmpty())
        return FString(TEXT("新勋章    "))+LastUnlock+(bSaved?TEXT(""):TEXT("    ·    未保存"));
    if(!bReady || !bSaved)return Summary();
    return FString::Printf(TEXT("本场 %d 连胜   ·   %s"),Stats.Streak,*NextGoal());
}
