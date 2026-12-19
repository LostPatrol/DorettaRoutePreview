async function scenario(ctx){
 const {pawn,pc}=ctx.peer;
 const vehicle=()=>actors('EscortMule')[0];
 const state=()=>attempt(()=>get(vehicle(),'State'));
 let uid=41;
 if(host){
   const pod=actors('BP_DropPod_Landing_C')[0];
   await until(()=>get(pod,'rampState')===2&&get(pod,'MuleSequenceComplete'),'ramp',40000);
   await wait(1600);
   const dir=call(pawn,'GetActorForwardVector');
   for(let k=0;k<50;k++){call(pawn,'AddMovementInput',dir,1,true);await wait(16)}
   const m=pos(actors('BP_Donkey_C')[0]);
   ctx.players.forEach((x,i)=>teleport(x,{...m,X:m.X+110,Y:m.Y+i*110,Z:m.Z+130}));
   await wait(2400);
   call(statics,'SetGlobalTimeDilation',pc,3);
   await wait(7500);
   await until(()=>{
     if(state()===1)return true;
     const buttons=[...actors('BP_EscortGarage_C'),...actors('EscortMule')]
      .flatMap(a=>call(a,'K2_GetComponentsByClass',StaticFindObject('/Script/Engine.ActorComponent'))||[])
      .filter(c=>/Usable.*? /i.test(name(c)));
     const ready=state()===0;
     const b=buttons.find(c=>ready?name(c).endsWith('ActivateMachineUsable'):/garage|cargo/i.test(name(c)));
     if(b){
       const p=pos(call(b,'GetOwner'));
       if(!ready&&Math.abs(p.Z-get(actors('EscortObjective')[0],'EscortMuleDropLocation').Z)>800)return false;
       call(pawn,'K2_SetActorLocation',{...p,Z:p.Z+360},false,{},true);
       log('press',{button:name(b)});
       call(call(pawn,'GetUseComponent'),'Server_SetState',{ActiveUsable:b,Key:0,UseId:uid++});
     }
     if(ready&&uid>44)call(vehicle(),'ActivateMule');
   },'launch',75000,2000);
   call(statics,'SetGlobalTimeDilation',pc,1);
 }
 await until(()=>state()===1,'moving',102000);
 await sync('drive');
 const v=vehicle();

 if(!cfg.install.Host?.paks?.length){
   for(let i=0;i<12;i++){
     const c=get(v,'Controller');
     const components=call(v,'K2_GetComponentsByClass',StaticFindObject('/Script/Engine.SplineComponent'));
     log('source',{
       state:state(),at:pos(v),controller:name(c),ai:actors('EscortMuleAIController').length,
       path:attempt(()=>get(c,'CurrentPath')?.length),stop:get(v,'NextStop'),
       splines:(components||[]).map(name),route:actors('BP_DorettaRoute_C').length
     });
     await wait(500);
   }
   return;
 }
 const manager=await until(()=>actors('BP_DorettaRoute_C')[0],'route',15000);
 const visible=()=>(get(manager,'CaveArrows')||[]).filter(a=>call(a,'IsVisible'));
 await until(()=>visible().length>=5,'cave arrows',12000);
 const snap=()=>{
   const a=visible(), p=get(manager,'Progress');
   const pts=a.map(t=>get(t,'RelativeLocation'));
   const far=Math.max(...pts.map(t=>distance(t,pos(v))));
   log('view',{p,pts,far,n:a.length,path:get(manager,'Route').length});
   return {n:a.length,first:pts[0],far};
 };
 const aim=()=>{
   const target=get(visible()[3],'RelativeLocation');
   const eye=call(call(statics,'GetPlayerCameraManager',pc,0),'GetCameraLocation');
   const rot=call(math,'FindLookAtRotation',eye,{...target,Z:target.Z+100});
   call(pc,'SetControlRotation',rot);
 };
 let mapCount=0;
 for(let i=0;i<3;i++){
   await sync('move'+i);
   if(host){
     const p=pos(v),f=call(v,'GetActorForwardVector');
     for(const x of ctx.players){
       const offset=name(x)===name(pawn)?-120:120;
       call(x,'K2_SetActorLocation',{X:p.X-f.X*75-f.Y*offset,Y:p.Y-f.Y*75+f.X*offset,Z:p.Z+420},false,{},true);
     }
   }
   await wait(900);
   aim();
   await wait(220);
   const a=snap();
   await windowEvent({op:'screen',name:'drive'+i});
   await wait(350);
   const b=snap();
   assert(a.n>=5&&a.n<=6&&distance(a.first,b.first)>1,'flow',[a.n,b.n]);
   if(!mapCount){
     const tab=windowEvent({op:'key',code:9,ms:2600});
     for(let k=0;k<18;k++){
       await wait(200);
       const scanner=get(manager,'Scanner');
       if(name(scanner)&&get(scanner,'IsLookingAtMap')){
         mapCount=get(manager,'Arrows').filter(a=>get(a,'bVisibleOnScanner')).length;
         if(mapCount>0)break;
       }
     }
     log('scanner',{mapCount});
     await tab;
   }
   await wait(3100);
 }
 assert(mapCount>0,'scanner route',mapCount);
 await sync('stop');
 if(host)call(statics,'SetGlobalTimeDilation',pc,4);
 await until(()=>state()===2,'fuel',110000,500);
 await wait(1300);
 assert(visible().length===0&&!get(manager,'Route')?.length,'parked',state());
}
