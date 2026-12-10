#pragma once

namespace rigkit {
namespace project {
class ComponentSerializerRegistry;

namespace serializers_detail {

void registerGeometrySerializers(ComponentSerializerRegistry& registry);
void registerRenderSceneSerializers(ComponentSerializerRegistry& registry);
void registerUiTextPaintSerializers(ComponentSerializerRegistry& registry);
void registerSpatialTailSerializers(ComponentSerializerRegistry& registry);

} // namespace serializers_detail
} // namespace project
} // namespace rigkit
