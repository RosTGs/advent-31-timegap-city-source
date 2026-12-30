#include "Facility.h"
#include "ArcAssets.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"

AFacilityRoom::AFacilityRoom(){
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Dock")));
    RootComponent->SetMobility(EComponentMobility::Static);
}
void AFacilityRoom::Bake(){
#if WITH_EDITOR
    if(!Catalog || GetWorld()->IsGameWorld())return;
    TArray<UActorComponent*> Old=GetInstanceComponents();
    for(auto* C:Old)if(C && C->ComponentHasTag("Arc"))C->DestroyComponent();
    using V=FVector;
    TMap<FString,UInstancedStaticMeshComponent*> Groups;
    auto attach=[&](USceneComponent* C){
        C->SetMobility(EComponentMobility::Static);
        C->SetupAttachment(RootComponent);
        C->ComponentTags.Add("Arc");
        AddInstanceComponent(C);
    };
    auto part=[&](FString Shape,V Center,V Dims,float Yaw=0,FString Material="",bool Solid=false,bool Roof=false){
        FString Key=Shape+Material+(Solid?"!":"_")+(Roof?"^":"");
        auto*& C=Groups.FindOrAdd(Key);
        if(!C){
            C=NewObject<UInstancedStaticMeshComponent>(this);
            attach(C); C->SetStaticMesh(ArcAssets::Mesh(Shape));
            if(Roof)C->ComponentTags.Add("Roof");
            if(auto* M=ArcAssets::Mat(Material))C->SetMaterial(0,M);
            C->SetCollisionProfileName(Solid?"BlockAll":"NoCollision");
            C->SetCastShadow(Shape!="Cube"||Solid);
        }
        if(!C->GetStaticMesh())return;
        FBox B=C->GetStaticMesh()->GetBoundingBox();
        V S=Dims/B.GetSize();
        FRotator R(0,Yaw,0);
        C->AddInstance(FTransform(R,Center-R.RotateVector(B.GetCenter()*S),S));
    };
    auto box=[&](V P,V Dim,FString M,bool Block=false){part("Cube",P,Dim,0,M,Block);};
    auto sign=[&](FString T,V P,float Yaw,float Size,FColor Ink=FColor(222,234,235)){
        auto* C=NewObject<UTextRenderComponent>(this); attach(C);
        C->SetRelativeLocationAndRotation(P,FRotator(0,Yaw,0)); C->SetHorizontalAlignment(EHTA_Center); C->SetVerticalAlignment(EVRTA_TextCenter);
        C->SetText(FText::FromString(T)); C->SetTextRenderColor(Ink); C->SetWorldSize(Size); C->RegisterComponent();
    };
    auto light=[&](V P,float Radius,float Power,bool Warm=false){
        auto* L=NewObject<UPointLightComponent>(this);attach(L);
        L->SetMobility(EComponentMobility::Movable);L->SetRelativeLocation(P);
        L->SetCastShadows(false); L->bUseInverseSquaredFalloff=false; L->SetAttenuationRadius(Radius); L->SetLightFalloffExponent(2.8f); L->SetIntensity(Power*1.85f);
        L->SetLightColor(Warm?FLinearColor(1,.65f,.35f):FLinearColor(.72f,.88f,1));L->RegisterComponent();
    };
    const FString White="ArcPorcelain",Dark="ArcCarbon",Amber="Amber",Teal="Cyan",Steel="StructuralSteel";
    auto floor=[&](double X,double Y,double D,double W){
        box({X+D*.5,Y,-22},{D,W,40},Dark,true);
        int A=FMath::CeilToInt(D/410),B=FMath::CeilToInt(W/410);
        for(int i=0;i<A;++i)for(int j=0;j<B;++j)
            part("Structure/FloorSlab",{X+D*(i+.5)/A,Y+W*((j+.5)/B-.5),-10},{D/A-1,W/B-1,20});
    };
    if(Index==0){
        // Public concourse. Each wing runs north from a common transverse gallery.
        double End=0;
        for(auto& Bay:Catalog->Bays)End=FMath::Max(End,Bay.Entry.X);
        floor(-750,0,End+1500,1200);
        box({End/2,-597,220},{End+1500,40,450},Dark,true);
        for(double x=-600;x<End+750;x+=600){
            part("Structure/WallPanel",{x,-565,210},{597,26,420});
            box({x,-430,0},{594,20,3},Amber); box({x,300,0},{596,10,3},Teal);
            light({x,0,390},980,3.5);
        }
        for(int k=0;k<3;++k){
            double X=Catalog->Bays[k*16].Entry.X-600,Ymax=600;
            for(int i=k*16;i<FMath::Min(Catalog->Bays.Num(),k*16+16);++i){
                auto& B=Catalog->Bays[i]; Ymax=FMath::Max(Ymax,B.Entry.Y+B.Size.Y*50+100);
            }
            const double Mid=(Ymax+600)*.5;
            floor(X-600,Mid,1200,Ymax-600);
            box({X,Ymax,300},{1200,40,600},Dark,true);
            sign(FString::Printf(TEXT("SECTOR   %c"),'A'+k),{X,Ymax-30,270},-90,120);
            for(double y=600;y<Ymax;y+=450){
                for(int s:{-1,1}){
                    box({X+380*s,y+220,1},{15,434,2},s>0?Teal:Amber);
                    box({X+80*s,y+220,1},{7,220,2},White);
                }
                part("Structure/CeilingIBeam",{X,y,650},{1200,38,56},0,"",false,true);
                part("Lighting/LinearLight",{X,y,604},{450,34,22},0,"",false,true);
                light({X,y,480},1020,3.3f);
            }
            for(int s:{-1,1}){
                double Cursor=600;
                for(int i=k*16;i<FMath::Min(Catalog->Bays.Num(),k*16+16);++i){
                    auto& B=Catalog->Bays[i]; if((B.Heading==0?1:-1)!=s)continue;
                    double Gap=B.Entry.Y-195-Cursor;
                    if(Gap>0) box({X+614*s,Cursor+Gap*.5,250},{25,Gap,500},Steel,true);
                    Cursor=B.Entry.Y+195;
                }
                if(Ymax>Cursor)box({X+614*s,(Cursor+Ymax)/2,250},{25,Ymax-Cursor,500},Steel,true);
            }
            sign(FString::Printf(TEXT("TIME  GAP     /     %c    %02d - %02d"),'A'+k,k*16+1,FMath::Min(46,k*16+16)),{X,-530,240},90,65);
            if(k<2){
                double Next=Catalog->Bays[k*16+16].Entry.X-600;
                box({(X+Next)/2,602,170},{Next-X-1200,24,340},Steel,true);
            }
        }
        for(double x:{-745.,End+745.})box({x,0,175},{20,1200,360},Dark,true);
    }else if(Catalog->Bays.IsValidIndex(Index-1)){
        auto& B=Catalog->Bays[Index-1];
        const double L=B.Size.X*100,W=B.Size.Y*100,H=B.Size.Z*100;
        FString Code=FString::Printf(TEXT("%02d   %s"),Index,*B.Code);
        FString Accent=Index>=32?"ArcMint":Index>=17?Amber:Teal;
        floor(0,0,L,W);
        int N=FMath::CeilToInt(L/450);
        for(int s:{-1,1}){
            double Y=s*(W*.5);
            box({L/2,Y+15*s,H/2},{L,34,H},Dark,true);
            for(int j=0;j<N;++j){
                double X=L*(j+.5)/N;
                part("Structure/WallPanel",{X,Y-s*11,H*.3},{L/N-4,24,H*.6},s>0?0:180);
                box({X,Y-s*17,H*.77},{L/N-5,38,H*.34},(j%4==1)?Dark:White);
                part("Structure/StructuralColumn",{L*(j+.02)/N,Y-s*33,H/2},{49,60,H});
                if(j%3==0)part("Openings/ControlRoomWindow",{X,Y-s*44,H*.73},{L/N*.78,24,H*.235},s>0?0:180);
                box({X,Y-s*45,46},{L/N-10,10,14},Accent);
                box({X,Y-s*35,H*.58},{L/N-4,20,7},Amber);
                if(j%2==0)part("Service/VentilationGrille",{X,Y-s*33,130},{125,22,82},s>0?0:180);
                else part("Lighting/LinearLight",{X,Y-s*50,308},{180,29,18});
                if(Index>7&&j%3==1){
                    FString Asset=Index<12?"Cargo/CargoCrateTall":Index<22?"Service/ServiceCabinet":Index<32?"Cargo/StorageRack":Index%2?"Laboratory/LaboratoryBench":"Laboratory/EquipmentRack";
                    part(Asset,{X,Y-s*113,87},{155,94,174},s>0?0:180,"",true);
                }
                if(s>0){
                    part("Structure/CeilingIBeam",{X,Y-W*.5,H-42},{W,40,58},90,"",false,true);
                    part("Lighting/LinearLight",{X,0,H-84},{FMath::Min(520.,W*.4),35,22},90,"",false,true);
                    for(int r:{-1,1})part("Structure/CeilingCassette",{X,r*W*.32,H},{L/N-4,W*.35,21},0,"",false,true);
                }
            }
            double Span=W/2-190;
            box({7,s*(190+Span/2),H/2},{26,Span,H},Dark,true);
            part("Openings/AirlockJamb",{15,s*211.,165},{55,44,330},90);
            box({-15,s*198.,155},{12,12,304},Teal);
            box({L/2,s*(W*.5-210),1},{L-120,14,1.8},White);
            box({L/2,172.*s,.5},{L-50,7,1},Accent);
            for(double x=235;x<L-90;x+=173)box({x,s*196.,1},{84,9,2},White);
            for(int i=0;i<2;++i){
                part("Cylinder",{305.+i*145,s*105.,.9},{105,105,1.4},0,Steel);
                part("Cylinder",{305.+i*145,s*105.,1.8},{83,83,1.1},0,Accent);
            }
        }
        part("Openings/AirlockHeader",{10,0,328},{470,56,52},90,"",true);
        box({0,0,420},{64,620,137},Dark,true);sign(Code,{-34,0,422},180,65);
        sign(TEXT("HUB"),{35,0,417},0,62);
        box({L+11,0,H*.5},{42,W,H},Dark,true);
        for(int i=-2;i<=2;i++){
            box({L-12,W*.193*i,H*.5},{21,W*.19,H*.95},i==0?Steel:White);
        }
        box({L-32,0,H*.62},{32,FMath::Min(1100.,W*.85),210},Dark);
        sign(Code,{L-51,0,H*.62},180,91);
        box({L-42,0,H*.62-101},{16,825,12},Accent);
        for(int s:{1,-1})box({L-32,s*W*.348,H*.44},{24,27,H*.83},Accent);
        if(W>=1800&&Index!=45){
            // Upper observation deck and steps along the outer edge.
            double Y=W/2-144;
            box({L*.65,Y,300},{L*.58,214,30},Steel,true);
            for(int i=0;i<18;++i){
                double Top=(i+1)*17.5;
                box({L*.36+(i-17.5)*30,Y,Top/2},{30,162,Top},Steel,true);
                box({L*.36+(i-17.85)*30,Y,Top+.3},{8,157,1},Amber);
            }
            for(int i=0;i<6;++i)part("Gallery/GalleryRailing",{L*(.36+.58*(i+.5)/6),Y-99,370},{L*.58/6,15,110},0,"",true);
        }
        for(int s:{-1,1}){
            const double Y=s*(W*.5-80);
            for(int i=0;i<FMath::CeilToInt(L/1300);i++){
                double X=690+i*1290;
                if(X>L-240)continue;
                part("Service/ServicePipeStraight",{X,Y,H*.8},{1120,38,38},s>0?0:180);
                part("Service/ServicePipeStraight",{X,Y,H*.8-64},{1120,25,25},s>0?0:180);
                box({X,Y,H*.8+33},{1130,18,9},Index>31?"ArcMint":"Amber");
                if(s<0){
                    box({X,Y+20,246},{435,16,121},Dark);
                    sign(FString::Printf(TEXT("%02d    %s"),Index,*B.Code),{X,Y+32,258},90,45);
                    box({X,Y+32,193},{424,7,8},Accent);
                }
            }
        }
        if(Index==10||Index==11||Index==37){
            for(double x=1290;x<L-530;x+=1530){
                for(int s:{1,-1})part("Structure/StructuralColumn",{x,s*1180.,305},{81,93,610});
                part("Structure/CeilingIBeam",{x,0,617},{2470,71,98},90,"",false,true);
                sign(FString::Printf(TEXT("%03d   M"),int(x/100)),{x-41,0,607},180,78);
                for(int s:{-1,1})box({x-36,s*627.,588},{18,557,17},Amber);
            }
        }
        if(Index==32||Index==36||Index==37||Index==38||Index==46){
            for(int s:{-1,1})for(double x=610;x<L-330;x+=395){
                V Bed(x,s*(W/2-252),28);
                part("Cylinder",Bed,{228,176,61},0,White);
                part("Cylinder",Bed+V(0,0,36),{216,161,19},0,Dark);
                for(int i=-1;i<=1;i++){
                    V Stem=Bed+V(55*i,12*i,109.+(i==0?44:0));
                    part(Index==32?"Sphere":"Cone",Stem,{72,76,Index==32?95.:187.},0,Index==32?"ArcSilt":i?"ArcLeaf":"ArcMint");
                }
            }
        }
        if(Index==33||Index==35||Index==44||Index==19){
            for(double x=990;x<L-860;x+=430)for(int s:{-1,1}){
                V Base(x,s*(W/2-265),0);
                part("Cargo/StorageRack",Base+V(0,0,150),{276,107,300},s>0?0:180);
                for(int t=0;t<3;t++)for(int z=0;z<3;z++)part("Cargo/CargoCrateLow",Base+V((t-1)*78,0,z*88+51),{71,67,63});
            }
        }
        if(Index==1){
            for(int s:{1,-1})for(int j=0;j<5;++j){
                double x=675+j*396,y=s*745.;
                part("Cylinder",{x,y,21},{210,210,45},0,Dark,true);
                part("Cylinder",{x,y,47},{190,190,8},0,Teal);
                part("Stations/SyncConsole",{x,y,124},{74,61,150},s==1?0:180);
                sign(FString::Printf(TEXT("TG  %02d"),j+1+(s>0?5:0)),{x,y,245},s==1?-90:90,39);
            }
            box({L*.79,0,204},{80,1050,408},Dark,true);
            sign(TEXT("TIME   GAP"),{L*.79-44,0,270},180,135);
            sign(TEXT("01    -    46       //       TRANSFER"),{L*.79-44,0,130},180,48,FColor(243,174,59));
        }
        if(Index==3)for(double X:{850.,1500.,2150.}){
            box({X,0,27},{50,810,54},Steel,true);box({X,0,54},{55,810,3},Amber);
        }
        if(Index==4){
            box({965,0,178},{630,400,72},Steel,true);
            for(int s:{-1,1}){
                box({965,s*187.,74},{630,25,148},White,true);
                box({965,s*158.,135},{623,7,8},Teal);
            }
            sign(TEXT("1.42 M"),{645,0,183},180,37);
        }
        if(Index==6||Index==7){
            for(int s:{-1,1})box({L-560,s*(W/4+82),175},{90,W/2-164,350},White,true);
            box({L-560,0,357},{130,W,70},Steel,true);
            sign(TEXT("AIRLOCK"),{L-629,0,357},180,49);
        }
        if(Index==13||Index==14||Index==16){
            box({L*.54,0,179},{L*.64,41,358},Steel,true);
            box({L*.54,0,362},{L*.64,46,9},Amber);
        }
        if(Index==30)for(int s:{-1,1}){
            double Y=s*450.,Radius=s<0?66:146;
            for(int t:{1,-1})box({2600,Y+t*(Radius+92),166},{125,184,332},White,true);
            box({2600,Y,310},{125,Radius*2,44},Amber,true);
        }
        if(Index==10||Index==11||Index==37){
            for(double x=900;x<L-500;x+=550)for(int s:{-1,1})part("Cylinder",{x,s*1010.,83},{64,64,169},0,Amber,true);
        }
        if(Index==46)box({L*.64,0,1},{L*.53,W*.54,3},Teal);
        int nx=FMath::CeilToInt(L/870),ny=FMath::CeilToInt(W/940);
        for(int x=0;x<nx;x++)for(int y=0;y<ny;y++)
            light({L*(x+.5)/nx,W*((y+.5)/ny-.5),FMath::Min(525.,H*.72)},1150,Index==15?1.25f:5.4f,Index%4==0&&y==0);
    }
    for(auto& G:Groups)G.Value->RegisterComponent();
    MarkPackageDirty();
#endif
}
