#include "ComponentSerializers.h"
#include "ComponentSerializersDetail.h"

#include "core/TypeJson.h"
#include "AddSerializer.h"
#include "CAnchor.h"
#include "CArc.h"
#include "CAssetRef.h"
#include "CCamera.h"
#include "CCurve.h"
#include "CDrawStyle.h"
#include "CEdgeSelection.h"
#include "CEllipse.h"
#include "CFaceSelection.h"
#include "CFontFace.h"
#include "CGroup.h"
#include "CGuide.h"
#include "CImageFit.h"
#include "CIndexedAtlas.h"
#include "CInstance.h"
#include "CLayer.h"
#include "CLight.h"
#include "CLine.h"
#include "CMesh.h"
#include "CNurbsSurface.h"
#include "COrbitDrive.h"
#include "CPaintClip.h"
#include "CPaintFilter.h"
#include "CPaintFilterStep.h"
#include "CPaintLibrary.h"
#include "CPaintMarker.h"
#include "CPaintMarkers.h"
#include "CPaintMask.h"
#include "CPaintOrder.h"
#include "CPaintPattern.h"
#include "CPalette.h"
#include "CPath.h"
#include "CPolygon.h"
#include "CRectangle.h"
#include "CRegularPolygon.h"
#include "CRelationship.h"
#include "CRenderBlend.h"
#include "CRenderEnvironment.h"
#include "CRenderMaterial.h"
#include "CRenderVisibility.h"
#include "CRing.h"
#include "CSelectable.h"
#include "CSpatialFrame.h"
#include "CSpline.h"
#include "CSpline3d.h"
#include "CStar.h"
#include "CTags.h"
#include "CText.h"
#include "CTextPath.h"
#include "CTransform.h"
#include "CUiPanel.h"
#include "EntityIdRemap.h"
#include "MeshEdge.h"
#include "MeshFaces.h"
#include "PathEllipticArc.h"
#include "ProjectJson.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace rigkit {
namespace {

using project::entityIdFromString;
using project::EntityIdMap;
using project::entityIdString;
using project::ordered_json;

bool serializeSpatialFrame(entt::registry& reg, entt::entity e, project::ordered_json& j) {
	if (!reg.all_of<ecs::CSpatialFrame>(e)) {
		return false;
	}
	const auto& f = reg.get<ecs::CSpatialFrame>(e);
	j["space"] = ecs::CSpatialFrame::spaceToId(f.space);
	j["unit"] = f.unit.empty() ? std::string("m") : f.unit;
	if (f.space == ecs::CSpatialFrame::kSpace2D) {
		j["right"] = ecs::CSpatialFrame::axisToId(f.right);
		j["up"] = ecs::CSpatialFrame::axisToId(f.up);
	} else {
		j["handedness"] = ecs::CSpatialFrame::handedToId(f.handedness);
		j["up"] = ecs::CSpatialFrame::axisToId(f.up);
		j["forward"] = ecs::CSpatialFrame::axisToId(f.forward);
	}
	j["frontFace"] = ecs::CSpatialFrame::frontToId(f.frontFace);
	return true;
}

bool deserializeSpatialFrame(entt::registry& reg, entt::entity e, const project::ordered_json& j) {
	if (!j.is_object() || !j.contains("space") || !j["space"].is_string()) {
		return false;
	}
	ecs::CSpatialFrame f;
	f.space = ecs::CSpatialFrame::spaceFromId(j["space"].get<std::string>());
	if (j.contains("unit") && j["unit"].is_string()) {
		f.unit = j["unit"].get<std::string>();
	}
	if (j.contains("up") && j["up"].is_string()) {
		f.up = ecs::CSpatialFrame::axisFromId(j["up"].get<std::string>());
	}
	if (j.contains("right") && j["right"].is_string()) {
		f.right = ecs::CSpatialFrame::axisFromId(j["right"].get<std::string>());
	}
	if (j.contains("forward") && j["forward"].is_string()) {
		f.forward = ecs::CSpatialFrame::axisFromId(j["forward"].get<std::string>());
	}
	if (j.contains("handedness") && j["handedness"].is_string()) {
		f.handedness = ecs::CSpatialFrame::handedFromId(j["handedness"].get<std::string>());
	}
	if (j.contains("frontFace") && j["frontFace"].is_string()) {
		f.frontFace = ecs::CSpatialFrame::frontFromId(j["frontFace"].get<std::string>());
	}
	reg.emplace_or_replace<ecs::CSpatialFrame>(e, std::move(f));
	return true;
}

/**
 * @brief `rig.spatial.anchor` from `CAnchor`.
 * @details Always writes `point` when the component is present (no silent
 * top-left omission: `rig.layout.page` requires `rig.spatial.anchor` on the
 * wire). `height` and `offset` travel only when they leave their defaults.
 */
bool serializeAnchor(entt::registry& reg, entt::entity e, project::ordered_json& j) {
	if (!reg.all_of<ecs::CAnchor>(e)) {
		return false;
	}
	const auto& a = reg.get<ecs::CAnchor>(e);
	j["point"] = ecs::CAnchor::pointToId(a.point);
	if (a.height != ecs::CAnchor::kHeightMin) {
		j["height"] = ecs::CAnchor::heightToId(a.height);
	}
	if (a.offset.x != 0.f || a.offset.y != 0.f) {
		j["offset"] = vec2ToJson(a.offset);
	}
	return true;
}

bool deserializeAnchor(entt::registry& reg, entt::entity e, const project::ordered_json& j) {
	if (!j.contains("point") || !j["point"].is_string()) {
		return false;
	}
	ecs::CAnchor a;
	a.point = ecs::CAnchor::pointFromId(j["point"].get<std::string>());
	if (j.contains("height") && j["height"].is_string()) {
		a.height = ecs::CAnchor::heightFromId(j["height"].get<std::string>());
	}
	if (j.contains("offset")) {
		a.offset = vec2FromJson(j["offset"], a.offset);
	}
	reg.emplace_or_replace<ecs::CAnchor>(e, a);
	return true;
}

bool serializeOrbitDrive(entt::registry& reg, entt::entity e, project::ordered_json& j) {
	if (!reg.all_of<ecs::COrbitDrive>(e)) {
		return false;
	}
	const auto& o = reg.get<ecs::COrbitDrive>(e);
	j["speed"] = o.speed;
	j["radius"] = o.radius;
	j["height"] = o.height;
	j["pitch"] = o.pitch;
	j["yaw"] = o.yaw;
	j["enabled"] = o.enabled;
	j["target"] = vec3ToJson(o.target);
	j["worldUp"] = o.worldUp == ecs::COrbitDrive::WorldUp::Z ? "z" : "y";
	return true;
}

bool deserializeOrbitDrive(entt::registry& reg, entt::entity e, const project::ordered_json& j) {
	ecs::COrbitDrive o;
	o.speed = j.value("speed", o.speed);
	o.radius = j.value("radius", o.radius);
	o.height = j.value("height", o.height);
	o.pitch = j.value("pitch", o.pitch);
	o.yaw = j.value("yaw", o.yaw);
	o.enabled = j.value("enabled", o.enabled);
	if (j.contains("target")) {
		o.target = vec3FromJson(j["target"], o.target);
	}
	const std::string up = j.value("worldUp", std::string{"y"});
	o.worldUp =
		(up == "z" || up == "Z") ? ecs::COrbitDrive::WorldUp::Z : ecs::COrbitDrive::WorldUp::Y;
	reg.emplace_or_replace<ecs::COrbitDrive>(e, o);
	return true;
}

} // namespace

namespace project {
namespace serializers_detail {

void registerSpatialTailSerializers(ComponentSerializerRegistry& registry) {
	using project::addBoolMemberSerializer;
	using project::addMarkerSerializer;
	using project::addSerializer;
	using project::EntityIdMap;

	addSerializer<ecs::CSpatialFrame>(registry, "SpatialFrame", "rig.spatial.frame",
									  serializeSpatialFrame, deserializeSpatialFrame);
	addSerializer<ecs::CAnchor>(registry, "Anchor", "rig.spatial.anchor", serializeAnchor,
								deserializeAnchor);
	addSerializer<ecs::COrbitDrive>(registry, "OrbitDrive", "x.rigkit.orbit_drive",
									serializeOrbitDrive, deserializeOrbitDrive);
}

} // namespace serializers_detail
} // namespace project
} // namespace rigkit
