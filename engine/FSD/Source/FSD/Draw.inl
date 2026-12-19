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

UK2Node_MacroInstance* GrowPool(UEdGraph* G, FPin Sized, const TCHAR* Pool, FPin MaxIndex)
{
    auto* Library = LoadObject<UBlueprint>(nullptr, TEXT("/Engine/EditorBlueprintResources/StandardMacros.StandardMacros"));
    auto** ForLoop = Library->MacroGraphs.FindByPredicate([](UEdGraph* M){ return M->GetFName() == TEXT("ForLoop"); });
    check(ForLoop);
    auto* Loop = Node<UK2Node_MacroInstance>(G);
    Loop->SetMacroGraph(*ForLoop);
    Loop->AllocateDefaultPins();
    Wire(Sized, Loop, TEXT("execute"));
    Wire(Out(ArrayCall(G, TEXT("Array_Length"), Pool)), Loop, TEXT("FirstIndex"));
    if (MaxIndex) Wire(MaxIndex, Loop, TEXT("LastIndex"));
    else Pin(Loop, TEXT("LastIndex"))->DefaultValue = TEXT("5");

    return Loop;
}

// A route revision rebuilds the spline once. The pool only grows to its longest route.
void Rebuild(UEdGraph* G, FPin Exec, UStaticMesh* Mesh, UStaticMesh* Cave)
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
    auto* Loop = GrowPool(G, Sized, TEXT("Arrows"), MaxIndex);
    AddArrow(G, Pin(Loop, TEXT("LoopBody")), Mesh);

    auto* Small = GrowPool(G, Pin(Loop, TEXT("Completed")), TEXT("CaveArrows"), nullptr);
    auto* Class = UStaticMeshComponent::StaticClass();
    auto* Add = Component(G, Pin(Small, TEXT("LoopBody")), Class, false);
    auto* Item = Cast(G, Out(Add), Class);
    auto* Collision = Call(G, Class, TEXT("SetCollisionEnabled"), Then(Add), Item);
    Pin(Collision, TEXT("NewType"))->DefaultValue = TEXT("NoCollision");
    auto* Shadow = Call(G, Class, TEXT("SetCastShadow"), Then(Collision), Item);
    Pin(Shadow, TEXT("NewCastShadow"))->DefaultValue = TEXT("false");
    auto* Capture = Call(G, Class, TEXT("SetHiddenInSceneCapture"), Then(Shadow), Item);
    Pin(Capture, TEXT("bValue"))->DefaultValue = TEXT("true");
    auto* Cull = Call(G, Class, TEXT("SetCullDistance"), Then(Capture), Item);
    Pin(Cull, TEXT("NewCullDistance"))->DefaultValue = TEXT("3000");
    auto* Hide = Call(G, Class, TEXT("SetVisibility"), Then(Cull), Item);
    Pin(Hide, TEXT("bNewVisibility"))->DefaultValue = TEXT("false");
    auto* Set = Call(G, Class, TEXT("SetStaticMesh"), Then(Hide), Item);
    Pin(Set, TEXT("NewMesh"))->DefaultObject = Cave;
    ArrayCall(G, TEXT("Array_Add"), TEXT("CaveArrows"), Then(Set), Item);
}

void Visible(UEdGraph* G, FPin Exec, FPin Arrow, bool Show)
{
    auto* Active = Branch(G, Exec, Read(G, TEXT("bVisibleOnScanner"), UTerrainScannerStaticMesh::StaticClass(), Arrow));
    auto* Toggle = Call(G, UTerrainScannerStaticMesh::StaticClass(), TEXT("SetVisibleOnScanner"),
        Show ? Else(Active) : Then(Active), Arrow);
    Pin(Toggle, TEXT("InShowOnScanner"))->DefaultValue = Show ? TEXT("true") : TEXT("false");
}

void CaveVisible(UEdGraph* G, FPin Exec, FPin Item, bool Show)
{
    auto* Class = USceneComponent::StaticClass();
    auto* Active = Branch(G, Exec, Out(Call(G, Class, TEXT("IsVisible"), nullptr, Item)));
    auto* Set = Call(G, Class, TEXT("SetVisibility"), Show ? Else(Active) : Then(Active), Item);
    Pin(Set, TEXT("bNewVisibility"))->DefaultValue = Show ? TEXT("true") : TEXT("false");
}

void DrawRoute(UEdGraph* G, UStaticMesh* Mesh, UStaticMesh* Cave)
{
    auto* Spline = USplineComponent::StaticClass();
    auto* Curve = Read(G, TEXT("Curve"));
    auto* Vehicle = Read(G, TEXT("Vehicle"));
    auto* Bound = Branch(G, EventPin(G, TEXT("DrawDozer")), Valid(G, Vehicle));

    auto* HavePath = Branch(G, Then(Bound), Math(G, TEXT("Greater_IntInt"),
        Out(ArrayCall(G, TEXT("Array_Length"), TEXT("Route"))), nullptr, TEXT("1")));
    auto* PreviouslyDrawn = Branch(G, Else(HavePath), Math(G, TEXT("Greater_IntInt"),
        Out(ArrayCall(G, TEXT("Array_Length"), TEXT("Cached"))), nullptr, TEXT("0")));
    auto* Hide = Each(G, Then(PreviouslyDrawn), Read(G, TEXT("Arrows")));
    auto* Clear = Each(G, Pin(Hide, TEXT("Completed")), Read(G, TEXT("CaveArrows")));
    CaveVisible(G, Pin(Clear, TEXT("LoopBody")), Pin(Clear, TEXT("Array Element")), false);
    ArrayCall(G, TEXT("Array_Clear"), TEXT("Cached"), Pin(Clear, TEXT("Completed")));
    Visible(G, Pin(Hide, TEXT("LoopBody")), Pin(Hide, TEXT("Array Element")), false);
    auto* Same = Call<UK2Node_CallArrayFunction>(G, UKismetArrayLibrary::StaticClass(), TEXT("Array_Identical"));
    Wire(Read(G, TEXT("Route")), Same, TEXT("ArrayA"));
    Wire(Read(G, TEXT("Cached")), Same, TEXT("ArrayB"));
    auto* Current = Branch(G, Then(HavePath), Out(Same));
    Rebuild(G, Else(Current), Mesh, Cave);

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

    // Use a fixed spacing independent of the scanner's full-length budget.
    auto* Drift = Math(G, TEXT("Multiply_FloatFloat"), Clock, nullptr, TEXT("80"));
    auto* WindowStart = Math(G, TEXT("Add_FloatFloat"), Read(G, TEXT("Progress")),
        Math(G, TEXT("Add_FloatFloat"), Math(G, TEXT("Percent_FloatFloat"), Drift, nullptr, TEXT("225")), nullptr, TEXT("245")));
    auto* NearLoop = Each(G, Start, Read(G, TEXT("CaveArrows")));
    auto* NearArrow = Pin(NearLoop, TEXT("Array Element"));
    auto* NearStep = Math(G, TEXT("Multiply_FloatFloat"), Pin(NearLoop, TEXT("Array Index")), nullptr, TEXT("225"));
    auto* NearDistance = Math(G, TEXT("Add_FloatFloat"), WindowStart, NearStep);
    auto* NearLength = Out(Call(G, Spline, TEXT("GetSplineLength"), nullptr, Curve));
    auto* End = Math(G, TEXT("FMin"), NearLength, Math(G, TEXT("Add_FloatFloat"), Read(G, TEXT("Progress")), nullptr, TEXT("1500")));
    auto* NearInRange = Branch(G, Pin(NearLoop, TEXT("LoopBody")), Math(G, TEXT("Less_FloatFloat"), NearDistance, End));
    auto* NearPose = Call(G, Spline, TEXT("GetTransformAtDistanceAlongSpline"), nullptr, Curve);
    Wire(NearDistance, NearPose, TEXT("Distance"));
    Pin(NearPose, TEXT("CoordinateSpace"))->DefaultValue = TEXT("World");
    auto* NearPlace = Call(G, USceneComponent::StaticClass(), TEXT("K2_SetWorldTransform"), Then(NearInRange), NearArrow);
    Wire(Out(NearPose), NearPlace, TEXT("NewTransform"));
    // Pass distances in spline space, including the actual end on a shortened route.
    auto* Data = UPrimitiveComponent::StaticClass();
    auto* Ahead = Call(G, Data, TEXT("SetCustomPrimitiveDataFloat"), Then(NearPlace), NearArrow);
    Pin(Ahead, TEXT("DataIndex"))->DefaultValue = TEXT("0");
    Wire(Math(G, TEXT("Subtract_FloatFloat"), NearDistance, Read(G, TEXT("Progress"))), Ahead, TEXT("Value"));
    auto* Left = Call(G, Data, TEXT("SetCustomPrimitiveDataFloat"), Then(Ahead), NearArrow);
    Pin(Left, TEXT("DataIndex"))->DefaultValue = TEXT("1");
    Wire(Math(G, TEXT("Subtract_FloatFloat"), End, NearDistance), Left, TEXT("Value"));
    CaveVisible(G, Then(Left), NearArrow, true);
    CaveVisible(G, Else(NearInRange), NearArrow, false);

    auto* Open = MapOpen(G, Pin(NearLoop, TEXT("Completed")));
    auto* Loop = Each(G, Open, Read(G, TEXT("Arrows")));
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
