#pragma once

/**
 * @file
 * @brief Register anim / mod codecs on a document serializer registry.
 * @details Covers tween / LFO / binding plus skeleton / bind / skin / clip /
 * track. Call only when **rigAnimComponent** is loaded so `registerComponent`
 * has announced the types (`rigSystems::setup` gates on that pack).
 */

namespace rigkit {
namespace project {
class ComponentSerializerRegistry;
}

namespace anim {

void registerProjectSerializers(project::ComponentSerializerRegistry& registry);

} // namespace anim
} // namespace rigkit
