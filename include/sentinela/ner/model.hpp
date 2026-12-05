#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "sentinela/types.hpp"

namespace sentinela::ner {

class ModelData;

class Model {
public:
    explicit Model(std::unique_ptr<ModelData> data);
    ~Model();
    Model(Model&&) noexcept;
    Model& operator=(Model&&) noexcept;

    [[nodiscard]] std::vector<Match> predict(std::string_view text) const;

    void save(const std::string& path) const;
    [[nodiscard]] static Model load(const std::string& path);

private:
    std::unique_ptr<ModelData> data_;
};

}  // namespace sentinela::ner
