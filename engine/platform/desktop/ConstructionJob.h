/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "app/diagnostics/ConstructionCommands.h"
#include <chrono>
#include <filesystem>
#include <memory>
namespace simapp { class App; }
namespace odh { namespace desktop {
// Explicit local diagnostic job. One bounded request sequence, never a server.
class ConstructionJob {
public:
    ConstructionJob(const std::filesystem::path& input,const std::filesystem::path& cache);
    bool Enabled() const {return !result_.empty();}
    // Closing the native window before completion is an interrupted job, not success.
    bool Failed() const {return failed_ || (Enabled() && !done_);}
    void Step(simapp::App& app);
private:
    simapp::diagnostic::CommandJson job_,responses_=simapp::diagnostic::CommandJson::array();
    std::filesystem::path result_;
    std::unique_ptr<simapp::diagnostic::ConstructionCommands> commands_;
    std::chrono::steady_clock::time_point started_=std::chrono::steady_clock::now();
    bool opening_=false,done_=false,failed_=false;
    size_t index_=0;
    void Finish(simapp::App& app,const std::string& error);
};
}}