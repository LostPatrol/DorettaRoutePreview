// Author the route geometry, material, and Blueprint used by the runtime.
#include "RouteAssetAuthor.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraphSchema_K2.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "StockEscort.h"
#include "Components/SplineComponent.h"
#include "K2Node_Event.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_CallArrayFunction.h"
#include "K2Node_CallFunction.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_EnumEquality.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_Self.h"
#include "K2Node_SpawnActorFromClass.h"
#include "K2Node_MacroInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"

#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "Modules/ModuleManager.h"
#include "StaticMeshAttributes.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, FSD, "FSD");

namespace
{
// This namespace is shared by the authoring and runtime asset lookup.
constexpr TCHAR Root[] = TEXT("/Game/DorettaRoutePreview/");
// Create or reopen an owned package by its short asset name.
UPackage* MakePackage(const TCHAR* Name)
{
    return CreatePackage(*(FString(Root) + Name));
}

// Save one asset with its runtime package identity.
bool Save(UObject* Asset)
{
    FAssetRegistryModule::AssetCreated(Asset);
    UPackage* Package = Asset->GetOutermost();
    const FString Path = FPackageName::LongPackageNameToFilename(Package->GetName(), TEXT(".uasset"));
    return UPackage::SavePackage(Package, Asset, RF_Public | RF_Standalone, *Path, GError);
}

// Match the scanner's BaseColor capture.
UMaterial* MakeMaterial(const TCHAR* Name)
{
    auto* Material = NewObject<UMaterial>(MakePackage(Name), Name, RF_Public | RF_Standalone);
    Material->TwoSided = true;
    auto* Color = NewObject<UMaterialExpressionConstant3Vector>(Material);
    Material->Expressions.Add(Color);
    Material->SetShadingModel(MSM_DefaultLit);
    Color->Constant = FLinearColor(1.0f, 0.56f, 0.035f);
    Material->BaseColor.Expression = Color;
    Material->PostEditChange();
    return Material;
}

// Extrude a convex polygon into a thin prism.
void AddPrism(FMeshDescription& Mesh, FPolygonGroupID Group, TArrayView<const FVector2D> Shape, float HalfHeight)
{
    FStaticMeshAttributes Attr(Mesh);
    auto Positions = Attr.GetVertexPositions();
    const int32 Count = Shape.Num();
    TArray<FVertexID> Vertices;
    for (const float Height : {-HalfHeight, HalfHeight})
    {
        for (const FVector2D& Point : Shape)
        {
            const FVertexID Vertex = Mesh.CreateVertex();
            Positions[Vertex] = FVector(Point.X, Point.Y, Height);
            Vertices.Add(Vertex);
        }
    }
    // Create independent corners so Unreal can recompute hard edges.
    const auto Triangle = [&](int32 A, int32 B, int32 C)
    {
        const FVertexInstanceID Instances[] = {
            Mesh.CreateVertexInstance(Vertices[A]), Mesh.CreateVertexInstance(Vertices[B]),
            Mesh.CreateVertexInstance(Vertices[C])
        };
        Mesh.CreatePolygon(Group, MakeArrayView(Instances));
    };
    for (int32 I = 1; I + 1 < Count; ++I)
    {
        Triangle(0, I + 1, I);
        Triangle(Count, Count + I, Count + I + 1);
    }
    for (int32 I = 0; I < Count; ++I)
    {
        const int32 Next = (I + 1) % Count;
        Triangle(I, Next, Count + Next);
        Triangle(I, Count + Next, Count + I);
    }
}

// The cave strip tilts up toward its tip so it reads from behind the drill.
UMaterial* CaveGold()
{
    auto* M = NewObject<UMaterial>(MakePackage(TEXT("M_CaveGold")), TEXT("M_CaveGold"), RF_Public | RF_Standalone);
    M->TwoSided = true;
    M->BlendMode = BLEND_Translucent;
    M->SetShadingModel(MSM_Unlit);
    M->bDisableDepthTest = true;
    auto* Color = NewObject<UMaterialExpressionConstant3Vector>(M);
    Color->Constant = FLinearColor(0.92f, 0.72f, 0.42f);
    M->Expressions.Add(Color);
    M->EmissiveColor.Expression = Color;

    // One layer per pixel. A closed mesh would accumulate opacity through both faces.
    auto* Alpha = NewObject<UMaterialExpressionCustom>(M);
    M->Expressions.Add(Alpha);
    Alpha->OutputType = CMOT_Float1;
    Alpha->Inputs.Reset();
    auto Bind = [&](const TCHAR* Key, UMaterialExpression* Value)
    {
        M->Expressions.Add(Value);
        auto& Input = Alpha->Inputs.AddDefaulted_GetRef();
        Input.InputName = Key;
        Input.Input.Connect(0, Value);
    };
    auto Expr = [&](const TCHAR* Type)
    {
        const FString Path = FString(TEXT("/Script/Engine.MaterialExpression")) + Type;
        return NewObject<UMaterialExpression>(M, FindObjectChecked<UClass>(nullptr, *Path));
    };
    Bind(TEXT("Tex"), Expr(TEXT("TextureCoordinate")));
    Bind(TEXT("SceneZ"), Expr(TEXT("SceneDepth")));
    Bind(TEXT("GuideZ"), Expr(TEXT("PixelDepth")));
    Bind(TEXT("Seconds"), Expr(TEXT("Time")));
    auto* Along = NewObject<UMaterialExpressionScalarParameter>(M);
    Along->ParameterName = TEXT("AheadCm");
    Along->bUseCustomPrimitiveData = true;
    Along->PrimitiveDataIndex = 0;
    Bind(TEXT("Ahead"), Along);
    auto* Remaining = NewObject<UMaterialExpressionScalarParameter>(M);
    Remaining->ParameterName = TEXT("ToEndCm");
    Remaining->bUseCustomPrimitiveData = true;
    Remaining->PrimitiveDataIndex = 1;
    Bind(TEXT("LeftCm"), Remaining);
    Alpha->Code = TEXT(
        "float2 q=(Tex-.5)*float2(80,116); "
        "float2 axis=float2(-44,50); q.y=abs(q.y); q.x-=22; "
        "float d=length(q-axis*saturate(dot(q,axis)/dot(axis,axis))); "
        "float band=1-smoothstep(3,8,d); "
        "float ends=smoothstep(245,480,Ahead)*smoothstep(0,260,LeftCm); "
        "float wave=.5+.5*cos(.009*(Ahead-Seconds*190)); "
        "float hidden=smoothstep(-3,12,GuideZ-SceneZ); "
        "float opacity=lerp(.16+.08*wave,.06+.04*wave,hidden); "
        "return opacity*band*ends*smoothstep(85,165,GuideZ)*(1-smoothstep(2400,2950,GuideZ));");
    M->Opacity.Connect(0, Alpha);
    M->PostEditChange();
    return M;
}

UStaticMesh* MakeMesh(const TCHAR* Name, UMaterial* Material, bool Cave = false)
{
    auto* Asset = NewObject<UStaticMesh>(MakePackage(Name), Name, RF_Public | RF_Standalone);
    FMeshDescription Mesh;
    FStaticMeshAttributes Attr(Mesh);
    Attr.Register();
    const FPolygonGroupID Group = Mesh.CreatePolygonGroup();
    const FName Slot(TEXT("Route"));
    Attr.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
    Asset->GetStaticMaterials().Add(FStaticMaterial(Material, Slot, Slot));
    if (Cave)
    {
        // A slightly tilted plane makes the V readable from behind the vehicle.
        auto Positions = Attr.GetVertexPositions();
        auto UV = Attr.GetVertexInstanceUVs();
        UV.SetNumIndices(1);
        TArray<FVertexInstanceID> Corners;
        for (auto T : {FVector2D(0,0), FVector2D(1,0), FVector2D(1,1), FVector2D(0,1)})
        {
            const auto Id = Mesh.CreateVertex();
            float X = (T.X - .5f) * 80.f;
            Positions[Id] = FVector(X, (T.Y - .5f) * 116.f, 235.f + .5f * X);
            auto Instance = Mesh.CreateVertexInstance(Id);
            UV.Set(Instance, 0, T);
            Corners.Add(Instance);
        }
        Mesh.CreatePolygon(Group, Corners);
    }
    else
    {
        for (float Y : {-65.f, 65.f})
        {
            const FVector2D Wing[] = {{55,0},{-16,Y},{-61,Y},{10,0}};
            AddPrism(Mesh, Group, MakeArrayView(Wing), 13.f);
        }
    }
    UStaticMesh::FBuildMeshDescriptionsParams Params;
    Params.bBuildSimpleCollision = false;
    const TArray<const FMeshDescription*> LodMeshes{&Mesh};
    return Asset->BuildFromMeshDescriptions(LodMeshes, Params) ? Asset : nullptr;
}

#include "Graph.inl"

// The entry point runs on both peers. Only the server starts the replicated actor.
UBlueprint* MakeInit(UClass* Route)
{
    auto* BP = Blueprint(TEXT("InitCave"));
    auto* G = BP->UbergraphPages[0];
    auto* Server = Branch(G, BeginPlay(G), Out(Call(G, UKismetSystemLibrary::StaticClass(), TEXT("IsServer"))));
    Timer(G, Then(Server), TEXT("FindDozer"), TEXT("1.0"));
    auto* Find = Call(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), EventPin(G, TEXT("FindDozer")));
    ClassPin(Find, TEXT("ActorClass"), AEscortMule::StaticClass());
    auto* Mule = Cast(G, Out(Find), AEscortMule::StaticClass());
    auto* Exists = Branch(G, Then(Find), Valid(G, Mule));
    auto* Ready = Branch(G, Then(Exists), StateIs(G, Mule, EEscortMissionState::Moving));
    auto* Existing = Call(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), Then(Ready));
    ClassPin(Existing, TEXT("ActorClass"), Route);
    auto* Found = Branch(G, Then(Existing), Valid(G, Out(Existing)));
    auto* Spawn = Node<UK2Node_SpawnActorFromClass>(G);
    Spawn->AllocateDefaultPins();
    ClassPin(Spawn, TEXT("Class"), Route);
    Wire(Out(Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"))), Spawn, TEXT("SpawnTransform"));
    Pin(Spawn, TEXT("CollisionHandlingOverride"))->DefaultValue = TEXT("AlwaysSpawn");
    Wire(Else(Found), Spawn, TEXT("execute"));
    Call(G, AActor::StaticClass(), TEXT("K2_DestroyActor"), Then(Found));
    Call(G, AActor::StaticClass(), TEXT("K2_DestroyActor"), Then(Spawn));
    FKismetEditorUtilities::CompileBlueprint(BP);
    return BP;
}

// Register manually so the component stays independent of the actor root.
UK2Node_CallFunction* Component(UEdGraph* G, FPin Exec, UClass* Class, bool Deferred)
{
    auto* Add = Call(G, AActor::StaticClass(), TEXT("AddComponentByClass"), Exec);
    ClassPin(Add, TEXT("Class"), Class);
    Pin(Add, TEXT("bManualAttachment"))->DefaultValue = TEXT("true");
    Pin(Add, TEXT("bDeferredFinish"))->DefaultValue = Deferred ? TEXT("true") : TEXT("false");
    Wire(Out(Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"))), Add, TEXT("RelativeTransform"));
    return Add;
}

void AddArrow(UEdGraph* G, FPin Exec, UStaticMesh* Mesh)
{
    auto* Scanner = UTerrainScannerStaticMesh::StaticClass();
    auto* Add = Component(G, Exec, Scanner, true);
    auto* Item = Cast(G, Out(Add), Scanner);
    auto* Made = Branch(G, Then(Add), Valid(G, Item));
    auto* Started = Node<UK2Node_VariableSet>(G);
    Started->VariableReference.SetExternalMember(TEXT("bVisibleAtBeginPlay"), Scanner);
    Started->AllocateDefaultPins();
    Wire(Then(Made), Started, TEXT("execute"));
    Wire(Item, Started, TEXT("self"));
    Pin(Started, TEXT("bVisibleAtBeginPlay"))->DefaultValue = TEXT("false");
    auto* Set = Call(G, Scanner, TEXT("SetStaticMesh"), Then(Started), Item);
    Pin(Set, TEXT("NewMesh"))->DefaultObject = Mesh;
    auto* Collision = Call(G, Scanner, TEXT("SetCollisionEnabled"), Then(Set), Item);
    Pin(Collision, TEXT("NewType"))->DefaultValue = TEXT("NoCollision");
    auto* Shadow = Call(G, Scanner, TEXT("SetCastShadow"), Then(Collision), Item);
    Pin(Shadow, TEXT("NewCastShadow"))->DefaultValue = TEXT("false");
    auto* Capture = Call(G, Scanner, TEXT("SetVisibleInSceneCaptureOnly"), Then(Shadow), Item);
    Pin(Capture, TEXT("bValue"))->DefaultValue = TEXT("true");
    auto* Finish = Call(G, AActor::StaticClass(), TEXT("FinishAddComponent"), Then(Capture));
    Wire(Item, Finish, TEXT("Component"));
    Pin(Finish, TEXT("bManualAttachment"))->DefaultValue = TEXT("true");
    Wire(Out(Call(G, UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"))), Finish, TEXT("RelativeTransform"));
    ArrayCall(G, TEXT("Array_Add"), TEXT("Arrows"), Then(Finish), Item);
}

// Only a changed array is transmitted by the engine. Never call a path setter on the game.
void Publish(UEdGraph* G, FPin Exec)
{
    auto* Server = Branch(G, Exec, Out(Call(G, AActor::StaticClass(), TEXT("HasAuthority"))));
    Timer(G, Then(Server), TEXT("ObserveDozer"), TEXT("0.4"));
    auto* Find = Call(G, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), EventPin(G, TEXT("ObserveDozer")));
    ClassPin(Find, TEXT("ActorClass"), AEscortMule::StaticClass());
    auto* Mule = Cast(G, Out(Find), AEscortMule::StaticClass());
    auto* Present = Branch(G, Then(Find), Valid(G, Mule));
    auto* Bound = Store(G, Then(Present), TEXT("Vehicle"), Mule);
    auto* Moving = Branch(G, Bound, StateIs(G, Mule, EEscortMissionState::Moving));
    auto* Controller = Cast(G, Out(Call(G, APawn::StaticClass(), TEXT("GetController"), nullptr, Mule)),
        AEscortMuleAIController::StaticClass());
    auto* Ready = Branch(G, Then(Moving), Valid(G, Controller));
    ArrayCall(G, TEXT("Array_Clear"), TEXT("Route"), Else(Ready));
    auto* Full = Call(G, AEscortMuleAIController::StaticClass(), TEXT("GetFullPath"), nullptr, Controller);
    Store(G, Then(Ready), TEXT("Route"), Pin(Full, TEXT("outPath")));
    ArrayCall(G, TEXT("Array_Clear"), TEXT("Route"), Else(Moving));
    Call(G, AActor::StaticClass(), TEXT("K2_DestroyActor"), Else(Present));
}

void DrawRoute(UEdGraph* G, UStaticMesh* Mesh, UStaticMesh* Cave);

UBlueprint* MakeRoute(UStaticMesh* Mesh, UStaticMesh* Cave)
{
    auto* BP = Blueprint(TEXT("BP_DorettaRoute"));
    using K = UEdGraphSchema_K2;
    Field(BP, TEXT("Vehicle"), K::PC_Object, AEscortMule::StaticClass(), false, true);
    Field(BP, TEXT("Route"), K::PC_Struct, TBaseStructure<FVector>::Get(), true, true);
    Field(BP, TEXT("Curve"), K::PC_Object, USplineComponent::StaticClass());
    Field(BP, TEXT("Arrows"), K::PC_Object, UTerrainScannerStaticMesh::StaticClass(), true);
    Field(BP, TEXT("CaveArrows"), K::PC_Object, UStaticMeshComponent::StaticClass(), true);
    Field(BP, TEXT("Cached"), K::PC_Struct, TBaseStructure<FVector>::Get(), true);
    Field(BP, TEXT("Scanner"), K::PC_Object, ATerrainScannerItem::StaticClass());
    Field(BP, TEXT("Spacing"), K::PC_Float);
    Field(BP, TEXT("Offset"), K::PC_Float);
    Field(BP, TEXT("Progress"), K::PC_Float);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    auto* G = BP->UbergraphPages[0];
    auto* Add = Component(G, BeginPlay(G), USplineComponent::StaticClass(), false);
    auto* Ready = Store(G, Then(Add), TEXT("Curve"), Cast(G, Out(Add), USplineComponent::StaticClass()));
    Publish(G, Timer(G, Ready, TEXT("DrawDozer"), TEXT("0.066667")));
    DrawRoute(G, Mesh, Cave);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return nullptr;
    auto* Defaults = CastChecked<AActor>(BP->GeneratedClass->GetDefaultObject());
    Defaults->SetReplicates(true);
    Defaults->bAlwaysRelevant = true;
    Defaults->NetUpdateFrequency = 3.f;
    return BP;
}

#include "Draw.inl"
}

int32 URouteAssetAuthorCommandlet::Main(const FString&)
{
    auto* Gold = MakeMaterial(TEXT("M_DozerGold"));
    auto* Arrow = MakeMesh(TEXT("SM_DozerChevron"), Gold);
    if (!Arrow || !Save(Gold) || !Save(Arrow)) return 1;
    auto* Glow = CaveGold();
    auto* Cave = MakeMesh(TEXT("SM_CaveChevron"), Glow, true);
    if (!Cave || !Save(Glow) || !Save(Cave)) return 1;
    auto* Route = MakeRoute(Arrow, Cave);
    if (!Route || !Save(Route)) return 1;
    auto* Init = MakeInit(Route->GeneratedClass);
    return Init->Status != BS_Error && Save(Init) ? 0 : 1;
}
