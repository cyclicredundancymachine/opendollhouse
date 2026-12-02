/* SPDX-License-Identifier: MPL-2.0 */
#include "ConstructionJob.h"
#include "app/App.h"
#include "app/LotScreen.h"
#include "app/front/FrontEnd.h"
#include "files/SafeFile.h"
#include <fstream>
#include <set>
#include <stdexcept>
namespace odh { namespace desktop {
using J=simapp::diagnostic::CommandJson;
ConstructionJob::ConstructionJob(const std::filesystem::path& input,const std::filesystem::path& cache){
    if(input.empty())return;
    if(std::filesystem::file_size(input)>65536)throw std::runtime_error("construction job exceeds 64 KiB");
    std::ifstream f(input);if(!f)throw std::runtime_error("cannot read construction job");job_=J::Parse(std::string(std::istreambuf_iterator<char>(f),{}));
    if(!job_.is_object())throw std::runtime_error("invalid construction job");
    const std::set<std::string> keys={"schema_version","job_id","house","commands"};
    for(const auto& pair:job_.Object())if(!keys.count(pair.first))throw std::runtime_error("unknown job field");
    if(!job_.contains("schema_version")||!job_["schema_version"].is_number_integer()||job_["schema_version"]!=1||
       !job_.contains("house")||!job_["house"].is_number_integer()||job_["house"].get<int64_t>()<1||job_["house"].get<int64_t>()>80||
       !job_.contains("job_id")||!job_["job_id"].is_string()||!job_.contains("commands")||!job_["commands"].is_array()||
       job_["commands"].empty()||job_["commands"].size()>32)throw std::runtime_error("invalid bounded construction job");
    const auto id=job_["job_id"].get<std::string>();
    if(id.empty()||id.size()>64||id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos)throw std::runtime_error("invalid construction job id");
    for(const auto& entry:job_["commands"].Array()){
        if(!entry.is_object()||entry.size()<2||entry.size()>3||!entry.contains("request")||!entry["request"].is_object()||
           !entry.contains("expected_ok")||!entry["expected_ok"].is_boolean())throw std::runtime_error("invalid job command envelope");
        for(const auto& pair:entry.Object())if(pair.first!="request"&&pair.first!="expected_ok"&&pair.first!="expected_error")throw std::runtime_error("unknown command envelope field");
        if(entry.contains("expected_error")&&!entry["expected_error"].is_string())throw std::runtime_error("invalid expected error");
        if(entry["request"].value("request_id",std::string{}).rfind("__",0)==0)throw std::runtime_error("reserved request id");
    }
    result_=cache/("construction-"+id+".json");
    if(std::filesystem::exists(result_))throw std::runtime_error("construction result already exists; use a new job id (no crash replay)");
}
void ConstructionJob::Finish(simapp::App& app,const std::string& error){
    failed_=!error.empty();done_=true;
    J result={{"schema_version",1},{"job_id",job_["job_id"]},{"ok",!failed_},{"error",error},
        {"commands",responses_},{"input_events_used",false},{"elapsed_ms",std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-started_).count()}};
    if(commands_)result["final"]=commands_->Execute(J{{"schema_version",1},{"request_id","__final"},{"op","query"},
        {"session_generation",commands_->Generation()},{"expected_revision",commands_->Revision()}});
    std::string why;if(!FSO::Files::SafeFile::WriteText(result_.string(),result.dump(2),&why))throw std::runtime_error("construction result write failed: "+why);
    std::printf("construction diagnostic: %s (%s)\n",failed_?"FAILED":"PASS",result_.string().c_str());
    app.QuitRequested=true;
}
void ConstructionJob::Step(simapp::App& app){
    if(!Enabled()||done_)return;
    try{
        if(std::chrono::steady_clock::now()-started_>std::chrono::minutes(5)){Finish(app,"diagnostic_timeout");return;}
        if(app.CurrentMode()==simapp::App::Mode::Error){Finish(app,"application_error");return;}
        if(!opening_){
            if(!app.Front()||app.Front()->CurrentState()!=simapp::front::FrontEnd::State::Neighbourhood)return;
            std::string error;if(!app.BeginConstructionDiagnostic(job_["house"].get<int>(),error)){Finish(app,error);return;}
            opening_=true;return;
        }
        if(app.CurrentMode()!=simapp::App::Mode::Live)return;
        app.Speed=0;if(app.Lot())app.Lot()->Speed=0;
        if(!app.ConstructionDiagnosticReady()){Finish(app,"session_not_ready");return;}
        if(!commands_)commands_=std::make_unique<simapp::diagnostic::ConstructionCommands>(app,
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        if(index_==job_["commands"].size()){Finish(app,"");return;}
        const auto& entry=job_["commands"][index_++];J request=entry["request"];
        // Explicit per-job handshake placeholder; revisions remain caller supplied.
        if(request.value("session_generation",std::string{})=="$session")request["session_generation"]=commands_->Generation();
        auto result=commands_->Execute(request);responses_.push_back(result);
        if(result.value("ok",false)!=entry["expected_ok"].get<bool>()||
            (entry.contains("expected_error")&&result.value("error",std::string{})!=entry["expected_error"].get<std::string>()))
            Finish(app,"unexpected_command_result");
    }catch(const std::exception& e){if(done_)throw;Finish(app,e.what());}
}
}}