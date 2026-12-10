#include "ComponentSerializers.h"
#include "ComponentSerializersDetail.h"

namespace rigkit {
namespace project {

void registerComponentSerializers(ComponentSerializerRegistry& registry) {
	serializers_detail::registerGeometrySerializers(registry);
	serializers_detail::registerRenderSceneSerializers(registry);
	serializers_detail::registerUiTextPaintSerializers(registry);
	serializers_detail::registerSpatialTailSerializers(registry);
}

} // namespace project
} // namespace rigkit
