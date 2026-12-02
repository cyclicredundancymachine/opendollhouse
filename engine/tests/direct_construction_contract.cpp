/* SPDX-License-Identifier: MPL-2.0 */
#include "app/App.h"
#include "app/diagnostics/ConstructionCommands.h"
#include <iostream>
#include <stdexcept>
using J=simapp::diagnostic::CommandJson;
int main(){try{
    simapp::App app;simapp::diagnostic::ConstructionCommands commands(app,"generation");int checks=0;
    auto request=[](const std::string& id){return J{{"schema_version",1},{"request_id",id},{"op","query"},{"session_generation","generation"},{"expected_revision",0}};};
    auto expect=[&](J r,const char* error){auto result=commands.Execute(r);if(result.value("ok",true)||result.value("error",std::string{})!=error)throw std::runtime_error(result.dump());++checks;};
    const auto decoded=J::Parse("{\"a\":[1,-2,true,\"\\uD83D\\uDE00\"],\"b\":null}");
    if(decoded["a"][size_t(0)].get<int>()!=1||decoded["a"][size_t(1)].get<int>()!=-2||!decoded["a"][size_t(2)].get<bool>()||J::Parse(decoded.dump())!=decoded)throw std::runtime_error("JSON round trip");++checks;
    for(const auto& invalid:std::vector<std::string>{"{\"x\":1,\"x\":2}","[1,]","{\"x\":1.0}","1e3","01","18446744073709551616","\"\\uD800\"","[true]false",std::string(18,'[')+std::string(18,']')}){
        bool rejected=false;try{(void)J::Parse(invalid);}catch(const std::exception&){rejected=true;}if(!rejected)throw std::runtime_error("invalid JSON accepted");++checks;
    }
    expect(J::array(),"invalid_request");
    auto r=request("schema");r["schema_version"]=2;expect(r,"integer_range");
    r=request("type");r["expected_revision"]=true;expect(r,"invalid_integer");
    r=request("overflow");r["expected_revision"]=18446744073709551615ULL;expect(r,"integer_range");
    r=request("unknown");r["op"]="set_budget";expect(r,"unsupported_operation");
    r=request("price");r["price"]=0;expect(r,"unsupported_field");
    r=request("stale");r["session_generation"]="old";expect(r,"stale_session");
    r=request("revision");r["expected_revision"]=1;expect(r,"stale_revision");
    r=request("../path");expect(r,"invalid_request_id");
    r=request("chair");r["op"]="place_chair";r["x"]=1;r["y"]=1;r["level"]=1;r["guid"]=1;r["direction"]=2;expect(r,"invalid_direction");
    r["request_id"]="level";r["direction"]=1;r["level"]=256;expect(r,"integer_range");
    r["request_id"]="negative";r["level"]=1;r["x"]=-1;expect(r,"integer_range");
    r=request("notready");expect(r,"session_not_ready");
    auto replay=commands.Execute(r);if(!replay.value("duplicate",false))throw std::runtime_error("duplicate not acknowledged");++checks;
    r["op"]="save";expect(r,"request_id_conflict");
    if(commands.Revision()!=0||app.Session())throw std::runtime_error("invalid request mutated state");++checks;
    std::cout<<checks<<" construction boundary checks passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}