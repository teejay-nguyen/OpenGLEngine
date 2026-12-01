#pragma once

#include <filesystem>
#include <vector>

class Application
{
public:
    // Opens `files` (models or folders of models); with none, shows the demo scene.
    void Run(const std::vector<std::filesystem::path>& files = {});
};
