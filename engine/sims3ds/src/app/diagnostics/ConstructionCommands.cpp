/* SPDX-License-Identifier: MPL-2.0 */
#include "app/diagnostics/ConstructionCommands.h"
#include "app/App.h"
#include "app/LotSession.h"
#include "app/LotScreen.h"
#include "app/buy/UICatalog.h"
#include "app/buy/UIObjectHolder.h"
#include "simantics/VM.h"
#include "simantics/VMContext.h"
#include "simantics/VMArchitecture.h"
#include "simantics/model/VMArchitectureCommand.h"
#include "simantics/entities/VMEntity.h"
#include "simantics/entities/VMAvatar.h"
#include "files/formats/iff/chunks/OBJD.h"
#include "world/model/LotTilePos.h"
#include <algorithm>
#include <limits>
#include <set>
#include <stdexcept>
namespace simapp { namespace diagnostic {
using J=simapp::diagnostic::CommandJson;
using namespace FSO::SimAntics::Model;
using namespace FSO::LotView::Model;
namespace {
long long number(const J& r,const char* key,long long lo,long long hi){
    if(!r.contains(key)||!r[key].is_number_integer())throw std::runtime_error("invalid_integer");
    if(r[key].is_number_unsigned()&&r[key].get<uint64_t>()>uint64_t(hi))throw std::runtime_error("integer_range");
    auto n=r[key].get<long long>();if(n<lo||n>hi)throw std::runtime_error("integer_range");return n;
}
J failure(const std::string& error){return J{{"ok",false},{"error",error}};}
}
ConstructionCommands::ConstructionCommands(App& a,std::string g):app_(a),bound_(a.Session()),generation_(std::move(g)){}
J ConstructionCommands::Snapshot(){
    auto s=app_.Session();auto arch=s->Context()->Architecture();
    J objects=J::array(),floor=J::array(),family=J::array(),buildable=J::array();
    for(auto e:s->VM()->Entities){if(!e->Object||!e->Object->OBJ)continue;auto p=e->Position();
        objects.push_back(J{{"id",e->ObjectID},{"guid",e->Object->OBJ->GUID},
            {"x16",p.x},{"y16",p.y},{"level",p.Level},{"direction",int(e->Direction())}});}
    std::sort(objects.Array().begin(),objects.Array().end(),[](const J& a,const J& b){return a["id"].get<int>()<b["id"].get<int>();});
    for(int y=0;y<arch->Height;++y)for(int x=0;x<arch->Width;++x){floor.push_back(arch->GetFloor(int16_t(x),int16_t(y),1).Pattern);buildable.push_back(!s->Context()->IsUserOutOfBounds(LotTilePos::FromBigTile(int16_t(x),int16_t(y),1)));}
    for(auto person:s->Family)family.push_back(person->ObjectID);
    return J{{"house",s->HouseNumber},{"funds",s->Budget()},{"width",arch->Width},{"height",arch->Height},
        {"objects",objects},{"floor",floor},{"family",family},{"buildable",buildable}};
}
J ConstructionCommands::Execute(const J& r){
    J out;std::string id;bool applying=false;
    try{
        if(!r.is_object())throw std::runtime_error("invalid_request");
        number(r,"schema_version",1,1);
        if(!r.contains("request_id")||!r["request_id"].is_string())throw std::runtime_error("invalid_request_id");
        id=r["request_id"].get<std::string>();
        if(id.empty()||id.size()>64||id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos)throw std::runtime_error("invalid_request_id");
        if(!r.contains("op")||!r["op"].is_string())throw std::runtime_error("invalid_operation");
        const auto op=r["op"].get<std::string>();
        const bool chair=op=="quote_chair"||op=="place_chair",floor=op=="quote_floor"||op=="set_floor";
        if(!chair&&!floor&&op!="query"&&op!="save")throw std::runtime_error("unsupported_operation");
        std::set<std::string> keys={"schema_version","request_id","op","session_generation","expected_revision"};
        if(chair||floor){keys.insert("x");keys.insert("y");keys.insert("level");keys.insert(chair?"guid":"pattern");}
        if(chair)keys.insert("direction");
        for(const auto& pair:r.Object())if(!keys.count(pair.first))throw std::runtime_error("unsupported_field");
        if(!r.contains("session_generation")||!r["session_generation"].is_string()||r["session_generation"]!=generation_)throw std::runtime_error("stale_session");
        auto rev=number(r,"expected_revision",0,std::numeric_limits<unsigned>::max());
        if(chair||floor){number(r,"x",0,255);number(r,"y",0,255);number(r,"level",1,1);
            number(r,chair?"guid":"pattern",1,chair?0xffffffffLL:65533);
            if(chair){auto d=number(r,"direction",1,64);if(d!=1&&d!=4&&d!=16&&d!=64)throw std::runtime_error("invalid_direction");}}
        if(auto found=results_.find(id);found!=results_.end()){
            if(found->second.first!=r.dump())throw std::runtime_error("request_id_conflict");
            out=found->second.second;out["duplicate"]=true;return out;
        }
        if(results_.size()>=64)throw std::runtime_error("request_limit");
        if(rev!=revision_)throw std::runtime_error("stale_revision");
        if(uncertain_)throw std::runtime_error("outcome_uncertain");
        if(app_.Session()!=bound_||!app_.ConstructionDiagnosticReady())throw std::runtime_error("session_not_ready");
        applying=true;out=Apply(r);
    }catch(const std::exception& e){if(applying)uncertain_=true;out=failure(e.what());}
    out["schema_version"]=1;out["request_id"]=id;out["session_generation"]=generation_;out["revision"]=revision_;
    if(!id.empty()&&id.size()<=64&&results_.size()<64&&!results_.count(id))results_[id]={r.dump(),out};
    return out;
}
J ConstructionCommands::Apply(const J& r){
    auto s=app_.Session();auto arch=s->Context()->Architecture();auto op=r["op"].get<std::string>();
    if(op=="query"){
        J chairs=J::array(),floors=J::array();std::set<uint32_t> seen;
        auto& cat=UICatalog::Get();
        for(auto e:cat.ByFunction(0,-1))if(seen.insert(e->GUID).second&&chairs.size()<256)
            chairs.push_back(J{{"guid",e->GUID},{"price",e->Price},{"name",e->Name}});
        for(auto e:cat.Floors())if(floors.size()<32&&e->ResID>0&&e->ResID<65534)
            floors.push_back(J{{"pattern",e->ResID},{"price",e->Price},{"name",e->Name}});
        return J{{"ok",true},{"state",Snapshot()},{"chairs",chairs},{"floors",floors}};
    }
    if(op=="save"){
        std::string error;bool ok=app_.SaveConstructionDiagnostic(error);
        if(!ok){uncertain_=true;return failure("save_failed_outcome_uncertain: "+error);}
        return J{{"ok",true},{"saved",true},{"state",Snapshot()}};
    }
    int x=r["x"].get<int>(),y=r["y"].get<int>();
    if(x>=arch->Width||y>=arch->Height||s->Context()->IsUserOutOfBounds(LotTilePos::FromBigTile(int16_t(x),int16_t(y),1)))return failure("outside_buildable_lot");
    const auto before=Snapshot();int cost=0;bool ok=false,quote=op=="quote_chair"||op=="quote_floor";
    J extra=J::object();
    if(op=="quote_chair"||op=="place_chair"){
        if(!UICatalog::Get().ByGUID(r["guid"].get<uint32_t>()))return failure("unknown_chair_guid");
        auto result=app_.Lot()->Holder->PlaceCatalogChair(r["guid"].get<uint32_t>(),x,y,1,Direction(r["direction"].get<int>()),quote);
                cost=result.Price;ok=result.Ok;extra["placement_error"]=result.Error;extra["object_id"]=result.ObjectID;
        if(result.Error==int(VMPlacementError::InsufficientFunds))extra["error"]="insufficient_funds";
        if(ok&&!quote){auto placed=s->VM()->GetObjectById(result.ObjectID);
            if(!placed||placed->Position()!=LotTilePos::FromBigTile(int16_t(x),int16_t(y),1)||
               int(placed->Direction())!=r["direction"].get<int>()){
                uncertain_=true;return failure("placement_postcondition_failed");}}
    }else{
        const auto pattern=r["pattern"].get<uint16_t>();bool found=false;
        for(auto e:UICatalog::Get().Floors())if(e->ResID==pattern){found=true;break;}
        if(!found)return failure("unknown_floor_pattern");
        if(arch->GetFloor(int16_t(x),int16_t(y),1).Pattern==pattern)return failure("no_change");
        VMArchitectureCommand c;c.Type=VMArchitectureCommandType::FLOOR_RECT;c.x=x;c.y=y;c.level=1;c.pattern=pattern;
        auto actor=s->SelectedSim();if(!actor)return failure("no_actor");c.CallerUID=actor->PersistID;
        std::vector<VMArchitectureCommand> commands{c};
        cost=arch->SimulateCommands(commands,false,false);
        if(!s->CanAfford(cost))return failure("insufficient_funds");
        ok=quote||s->RunArchitecture(commands,cost);
        if(!quote)ok=ok&&arch->GetFloor(int16_t(x),int16_t(y),1).Pattern==pattern;
    }
    const auto after=Snapshot();
    if((quote||!ok)&&before!=after){uncertain_=true;return failure("unexpected_state_change");}
    if(!quote&&ok){
        if(after["funds"].get<int>()!=before["funds"].get<int>()-cost){uncertain_=true;return failure("funds_postcondition_failed");}
        ++revision_;
    }
    extra["ok"]=ok;extra["cost"]=cost;extra["funds_before"]=before["funds"];extra["funds_after"]=after["funds"];
    extra["quote_only"]=quote;if(!ok&&!extra.contains("error"))extra["error"]="placement_rejected";
    return extra;
}
}}