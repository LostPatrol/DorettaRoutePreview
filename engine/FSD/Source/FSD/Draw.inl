// Cache the local scanner, including on a guest with several remote scanner items.
FPin MapOpen(UEdGraph* G, FPin Exec)
{
    auto* ScannerClass = ATerrainScannerItem::StaticClass();
    auto* Local = Out(Call(G, UGameplayStatics::StaticClass(), TEXT("GetPlayerPawn")));
    auto* Scanner = Read(G, TEXT("Scanner"));
    auto* Cached = Branch(G, Exec, Valid(G, Scanner));
    auto* Find = Call(G, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), Else(Cached));
    ClassPin(Find, TEXT("ActorClass"), ScannerClass);
    auto* Loop = Each(G, Then(Find), Pin(Find, TEXT("OutActors")));
    auto* Item = Cast(G, Pin(Loop, TEXT("Array Element")), ScannerClass);
    auto* Owner = Out(Call(G, AActor::StaticClass(), TEXT("GetOwner"), nullptr, Item));
    auto* OurItem = Branch(G, Pin(Loop, TEXT("LoopBody")), Math(G, TEXT("EqualEqual_ObjectObject"), Owner, Local));
    Store(G, Then(OurItem), TEXT("Scanner"), Item);
    return Then(Branch(G, Then(Cached), Read(G, TEXT("IsLookingAtMap"), ScannerClass, Scanner)));
}

// A route revision rebuilds the spline once. The pool only grows to its longest route.
void Rebuild(UEdGraph* G, FPin Exec, UStaticMesh* Mesh)
{
    auto* Spline = USplineComponent::StaticClass();
    auto* Cache = Store(G, Exec, TEXT("Cached"), Read(G, TEXT("Route")));
    auto* Points = Call(G, Spline, TEXT("SetSplinePoints"), Cache, Read(G, TEXT("Curve")));
    Wire(Read(G, TEXT("Cached")), Points, TEXT("Points"));
    Pin(Points, TEXT("CoordinateSpace"))->DefaultValue = TEXT("World");
    Pin(Points, TEXT("bUpdateSpline"))->DefaultValue = TEXT("true");
    auto* Length = Out(Call(G, Spline, TEXT("GetSplineLength"), nullptr, Read(G, TEXT("Curve"))));
    auto* Spacing = Math(G, TEXT("FMax"), Math(G, TEXT("Divide_FloatFloat"), Length, nullptr, TEXT("191.0")),
        nullptr, TEXT("225.0"));
    auto* Sized = Store(G, Then(Points), TEXT("Spacing"), Spacing);
    auto* Steps = Math(G, TEXT("Divide_FloatFloat"), Length, Read(G, TEXT("Spacing")));
    auto* MaxIndex = Math(G, TEXT("FTrunc"), Math(G, TEXT("FMin"), Steps, nullptr, TEXT("191")));
    auto* Library = LoadObject<UBlueprint>(nullptr, TEXT("/Engine/EditorBlueprintResources/StandardMacros.StandardMacros"));
    auto** ForLoop = Library->MacroGraphs.FindByPredicate([](UEdGraph* M){ return M->GetFName() == TEXT("ForLoop"); });
    check(ForLoop);
    auto* Loop = Node<UK2Node_MacroInstance>(G);
    Loop->SetMacroGraph(*ForLoop);
    Loop->AllocateDefaultPins();
    Wire(Sized, Loop, TEXT("execute"));
    Wire(Out(ArrayCall(G, TEXT("Array_Length"), TEXT("Arrows"))), Loop, TEXT("FirstIndex"));
    Wire(MaxIndex, Loop, TEXT("LastIndex"));
    AddArrow(G, Pin(Loop, TEXT("LoopBody")), Mesh);
}

void Visible(UEdGraph* G, FPin Exec, FPin Arrow, bool Show)
{
    auto* Active = Branch(G, Exec, Read(G, TEXT("bVisibleOnScanner"), UTerrainScannerStaticMesh::StaticClass(), Arrow));
    auto* Toggle = Call(G, UTerrainScannerStaticMesh::StaticClass(), TEXT("SetVisibleOnScanner"),
        Show ? Else(Active) : Then(Active), Arrow);
    Pin(Toggle, TEXT("InShowOnScanner"))->DefaultValue = Show ? TEXT("true") : TEXT("false");
}

void DrawRoute(UEdGraph* G, UStaticMesh* Mesh)
{
    auto* Spline = USplineComponent::StaticClass();
    auto* Curve = Read(G, TEXT("Curve"));
    auto* Vehicle = Read(G, TEXT("Vehicle"));
    auto* Bound = Branch(G, EventPin(G, TEXT("DrawDozer")), Valid(G, Vehicle));
    auto* Open = MapOpen(G, Then(Bound));
    auto* HavePath = Branch(G, Open, Math(G, TEXT("Greater_IntInt"),
        Out(ArrayCall(G, TEXT("Array_Length"), TEXT("Route"))), nullptr, TEXT("1")));
    auto* PreviouslyDrawn = Branch(G, Else(HavePath), Math(G, TEXT("Greater_IntInt"),
        Out(ArrayCall(G, TEXT("Array_Length"), TEXT("Cached"))), nullptr, TEXT("0")));
    auto* Hide = Each(G, Then(PreviouslyDrawn), Read(G, TEXT("Arrows")));
    ArrayCall(G, TEXT("Array_Clear"), TEXT("Cached"), Pin(Hide, TEXT("Completed")));
    Visible(G, Pin(Hide, TEXT("LoopBody")), Pin(Hide, TEXT("Array Element")), false);
    auto* Same = Call<UK2Node_CallArrayFunction>(G, UKismetArrayLibrary::StaticClass(), TEXT("Array_Identical"));
    Wire(Read(G, TEXT("Route")), Same, TEXT("ArrayA"));
    Wire(Read(G, TEXT("Cached")), Same, TEXT("ArrayB"));
    auto* Current = Branch(G, Then(HavePath), Out(Same));
    Rebuild(G, Else(Current), Mesh);

    auto* Closest = Call(G, Spline, TEXT("FindInputKeyClosestToWorldLocation"), nullptr, Curve);
    Wire(Out(Call(G, AActor::StaticClass(), TEXT("K2_GetActorLocation"), nullptr, Vehicle)), Closest, TEXT("WorldLocation"));
    auto* Travel = Call(G, Spline, TEXT("GetDistanceAlongSplineAtSplineInputKey"), nullptr, Curve);
    Wire(Out(Closest), Travel, TEXT("InKey"));
    auto* Project = Store(G, Then(Current), TEXT("Progress"), Out(Travel));
    auto* Clock = Out(Call(G, UGameplayStatics::StaticClass(), TEXT("GetTimeSeconds")));
    auto* Flow = Math(G, TEXT("Multiply_FloatFloat"), Clock, nullptr, TEXT("165.0"));
    auto* Phase = Math(G, TEXT("Percent_FloatFloat"), Flow, Read(G, TEXT("Spacing")));
    auto* Start = Store(G, Project, TEXT("Offset"), Math(G, TEXT("Add_FloatFloat"),
        Math(G, TEXT("Add_FloatFloat"), Read(G, TEXT("Progress")), Phase), nullptr, TEXT("245.0")));

    auto* Loop = Each(G, Start, Read(G, TEXT("Arrows")));
    auto* Arrow = Pin(Loop, TEXT("Array Element"));
    auto* Step = Math(G, TEXT("Multiply_FloatFloat"), Pin(Loop, TEXT("Array Index")), Read(G, TEXT("Spacing")));
    auto* Distance = Math(G, TEXT("Add_FloatFloat"), Read(G, TEXT("Offset")), Step);
    auto* Length = Out(Call(G, Spline, TEXT("GetSplineLength"), nullptr, Curve));
    auto* InRange = Branch(G, Pin(Loop, TEXT("LoopBody")), Math(G, TEXT("Less_FloatFloat"), Distance, Length));
    auto* Pose = Call(G, Spline, TEXT("GetTransformAtDistanceAlongSpline"), nullptr, Curve);
    Wire(Distance, Pose, TEXT("Distance"));
    Pin(Pose, TEXT("CoordinateSpace"))->DefaultValue = TEXT("World");
    auto* Place = Call(G, USceneComponent::StaticClass(), TEXT("K2_SetWorldTransform"), Then(InRange), Arrow);
    Wire(Out(Pose), Place, TEXT("NewTransform"));
    Visible(G, Then(Place), Arrow, true);
    Visible(G, Else(InRange), Arrow, false);
}
