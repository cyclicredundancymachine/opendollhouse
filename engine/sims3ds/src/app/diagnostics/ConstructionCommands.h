/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "app/diagnostics/CommandJson.h"
#include <map>
#include <string>
namespace simapp { class App; class LotSession; namespace diagnostic {
// One paused, exclusive diagnostic session. No networking or background thread.
// Catalog/state are read from the live engine. Requests never supply prices/paths.
class ConstructionCommands {
public:
    ConstructionCommands(App& app, std::string generation);
    simapp::diagnostic::CommandJson Execute(const simapp::diagnostic::CommandJson& request);
    const std::string& Generation() const { return generation_; }
    unsigned Revision() const { return revision_; }
private:
    App& app_; LotSession* bound_;
    std::string generation_; unsigned revision_=0;
    bool uncertain_=false;
    std::map<std::string,std::pair<std::string,simapp::diagnostic::CommandJson>> results_;
    simapp::diagnostic::CommandJson Snapshot();
    simapp::diagnostic::CommandJson Apply(const simapp::diagnostic::CommandJson& request);
};
}}