#pragma once

/**
 * @file
 * @brief Floor `.rig` codecs for `rigComponent` PODs - filed by **rigSystems**.
 * @details Covers spatial (`CTransform`, `CSpatialFrame`, `CAnchor`, `CRelationship`,
 * `CGroup`, `CLayer`, `CTags`, `CInstance`, `COrbitDrive`), 2D geometry, paint and render
 * state (`CDrawStyle`, `CRenderVisibility`, `CRenderBlend`, `CImageFit`, `CPalette`), and
 * text / asset / code / editor marks. 3D scene, UI, paint-reference, and mesh-edit PODs
 * are filed by **rig3D**, **rigGui**, **rigColorspace**, and **rigMeshEdit**.
 */

namespace rigkit {
namespace project {

class ComponentSerializerRegistry;

/**
 * @brief File the floor codecs on a document registry.
 * @details Call from `rigSystems::setup` with `ecs->serializers()`. It does not
 * register the components themselves.
 */
void registerComponentSerializers(ComponentSerializerRegistry& registry);

} // namespace project
} // namespace rigkit
