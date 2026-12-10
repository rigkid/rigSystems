#include "ComponentSerializers.h"

#include "core/TypeJson.h"
#include "ecs/AddSerializer.h"
#include "ecs/EntityIdRemap.h"
#include "CAnchor.h"
#include "CArc.h"
#include "CAssetRef.h"
#include "CCode.h"
#include "CCurve.h"
#include "CDrawStyle.h"
#include "CEllipse.h"
#include "CFontFace.h"
#include "CGroup.h"
#include "CGuide.h"
#include "CImageFit.h"
#include "CInstance.h"
#include "CLayer.h"
#include "CLine.h"
#include "COrbitDrive.h"
#include "CPalette.h"
#include "CPath.h"
#include "CPolygon.h"
#include "CRectangle.h"
#include "CRegularPolygon.h"
#include "CRelationship.h"
#include "CRenderBlend.h"
#include "CRenderVisibility.h"
#include "CRing.h"
#include "CSelectable.h"
#include "CSpatialFrame.h"
#include "CSpline.h"
#include "CStar.h"
#include "CTags.h"
#include "CText.h"
#include "CTextPath.h"
#include "CTransform.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace rigkit {
namespace {

using project::entityIdFromString;
using project::EntityIdMap;
using project::entityIdString;
using project::ordered_json;

entt::entity readEntityRef(const ordered_json& j, const char* key) {
	if (!j.contains(key) || !j[key].is_string()) {
		return entt::null;
	}
	return entityIdFromString(j[key].get<std::string>());
}

void remapEntityField(entt::entity& e, const EntityIdMap& idMap) {
	if (e == entt::null) {
		return;
	}
	const auto it = idMap.find(static_cast<std::uint32_t>(e));
	e = (it != idMap.end()) ? it->second : entt::null;
}

// ---------------------------------------------------------------------------
// Spatial
// ---------------------------------------------------------------------------

bool serializeTransform(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CTransform>(e)) {
		return false;
	}
	const auto& t = reg.get<ecs::CTransform>(e);
	j["position"] = vec3ToJson(t.position);
	j["rotation"] = quatToJson(t.rotation);
	j["scale"] = vec3ToJson(t.scale);
	if (t.shear != glm::vec3(0.0f)) {
		j["shear"] = vec3ToJson(t.shear); // Optional in the schema - absent = none.
	}
	// Omit editor euler and derived world matrix.
	return true;
}

bool deserializeTransform(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CTransform t;
	if (j.contains("position")) {
		t.position = vec3FromJson(j["position"], t.position);
	}
	if (j.contains("scale")) {
		t.scale = vec3FromJson(j["scale"], t.scale);
	}
	if (j.contains("shear")) {
		t.shear = vec3FromJson(j["shear"], t.shear);
	}
	if (j.contains("rotation")) {
		t.setRotationQuat(quatFromJson(j["rotation"], t.rotation));
	}
	t.world = glm::mat4(1.0f);
	reg.emplace_or_replace<ecs::CTransform>(e, t);
	return true;
}

/**
 * @brief `rig.spatial.frame` from `CSpatialFrame`.
 * @details Always writes every required field for the chosen `space` (`2d` or `3d`).
 */
bool serializeSpatialFrame(entt::registry& reg, entt::entity e, ordered_json& j) {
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

bool deserializeSpatialFrame(entt::registry& reg, entt::entity e, const ordered_json& j) {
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
bool serializeAnchor(entt::registry& reg, entt::entity e, ordered_json& j) {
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

bool deserializeAnchor(entt::registry& reg, entt::entity e, const ordered_json& j) {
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

bool serializeRelationship(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CRelationship>(e)) {
		return false;
	}
	const auto& r = reg.get<ecs::CRelationship>(e);
	if (r.parent == entt::null) {
		j["parent"] = nullptr;
	} else {
		j["parent"] = entityIdString(r.parent);
	}
	if (r.order != 0) {
		j["order"] = r.order;
	}
	return true;
}

bool deserializeRelationship(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CRelationship r;
	// Parks the saved handle here; the load pass remaps it to the live entity
	// once every id in the document has been seen.
	if (j.contains("parent") && j["parent"].is_string()) {
		r.parent = entityIdFromString(j["parent"].get<std::string>());
	} else {
		r.parent = entt::null;
	}
	r.order = j.value("order", 0);
	reg.emplace_or_replace<ecs::CRelationship>(e, r);
	return true;
}

bool serializeLayer(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CLayer>(e)) {
		return false;
	}
	const auto& l = reg.get<ecs::CLayer>(e);
	j["order"] = l.order;
	j["locked"] = l.locked;
	j["rgba"] = colorToJson({l.colorR, l.colorG, l.colorB, l.colorA});
	return true;
}

bool deserializeLayer(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CLayer l;
	if (reg.all_of<ecs::CLayer>(e)) {
		l = reg.get<ecs::CLayer>(e);
	}
	l.order = j.value("order", l.order);
	l.locked = j.value("locked", l.locked);
	if (j.contains("rgba")) {
		const glm::vec4 rgba = rgbaFromJson(j["rgba"], {l.colorR, l.colorG, l.colorB, l.colorA});
		l.colorR = rgba.r;
		l.colorG = rgba.g;
		l.colorB = rgba.b;
		l.colorA = rgba.a;
	}
	reg.emplace_or_replace<ecs::CLayer>(e, l);
	return true;
}

bool serializeLayerVisible(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CLayer>(e)) {
		return false;
	}
	if (reg.all_of<ecs::CRenderVisibility>(e)) {
		return false; // Contract hide bit lives on rig.render.visibility
	}
	const auto& l = reg.get<ecs::CLayer>(e);
	if (l.visible) {
		return false; // default on the wire
	}
	j["visible"] = false;
	return true;
}

bool deserializeLayerVisible(entt::registry& reg, entt::entity e, const ordered_json& j) {
	auto& l = reg.get_or_emplace<ecs::CLayer>(e);
	l.visible = j.value("visible", l.visible);
	return true;
}

bool serializeTags(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CTags>(e)) {
		return false;
	}
	const auto& t = reg.get<ecs::CTags>(e);
	j["tags"] = t.tags;
	return true;
}

bool deserializeTags(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CTags t;
	if (reg.all_of<ecs::CTags>(e)) {
		t = reg.get<ecs::CTags>(e);
	}
	if (j.contains("tags") && j["tags"].is_array()) {
		t.tags.clear();
		for (const auto& entry : j["tags"]) {
			if (entry.is_string()) {
				t.add(entry.get<std::string>());
			}
		}
	}
	reg.emplace_or_replace<ecs::CTags>(e, std::move(t));
	return true;
}

bool serializeInstance(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CInstance>(e)) {
		return false;
	}
	const auto src = reg.get<ecs::CInstance>(e).source;
	if (src == entt::null) {
		return false;
	}
	j["source"] = entityIdString(src);
	return true;
}

bool deserializeInstance(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CInstance i;
	i.source = readEntityRef(j, "source");
	reg.emplace_or_replace<ecs::CInstance>(e, i);
	return true;
}

void remapInstance(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CInstance>()) {
		remapEntityField(reg.get<ecs::CInstance>(entity).source, idMap);
	}
}

bool serializeOrbitDrive(entt::registry& reg, entt::entity e, ordered_json& j) {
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

bool deserializeOrbitDrive(entt::registry& reg, entt::entity e, const ordered_json& j) {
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

// ---------------------------------------------------------------------------
// 2D geometry
// ---------------------------------------------------------------------------

// Field names below are the Contract's own; the writer keys each blob by schema id.

bool serializeRectangle(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CRectangle>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CRectangle>(e);
	j["x"] = s.x;
	j["y"] = s.y;
	j["width"] = s.width;
	j["height"] = s.height;
	j["cornerRadius"] = s.cornerRadius;
	return true;
}

bool deserializeRectangle(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CRectangle s;
	s.x = j.value("x", s.x);
	s.y = j.value("y", s.y);
	s.width = j.value("width", s.width);
	s.height = j.value("height", s.height);
	s.cornerRadius = j.value("cornerRadius", s.cornerRadius);
	reg.emplace_or_replace<ecs::CRectangle>(e, s);
	return true;
}

bool serializeEllipse(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CEllipse>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CEllipse>(e);
	j["cx"] = s.cx;
	j["cy"] = s.cy;
	j["rx"] = s.rx;
	j["ry"] = s.ry;
	return true;
}

bool deserializeEllipse(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CEllipse s;
	s.cx = j.value("cx", s.cx);
	s.cy = j.value("cy", s.cy);
	s.rx = j.value("rx", s.rx);
	s.ry = j.value("ry", s.ry);
	reg.emplace_or_replace<ecs::CEllipse>(e, s);
	return true;
}

bool serializeLine(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CLine>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CLine>(e);
	j["x1"] = s.x1;
	j["y1"] = s.y1;
	j["x2"] = s.x2;
	j["y2"] = s.y2;
	return true;
}

bool deserializeLine(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CLine s;
	s.x1 = j.value("x1", s.x1);
	s.y1 = j.value("y1", s.y1);
	s.x2 = j.value("x2", s.x2);
	s.y2 = j.value("y2", s.y2);
	reg.emplace_or_replace<ecs::CLine>(e, s);
	return true;
}

bool serializePolygon(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPolygon>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CPolygon>(e);
	auto points = ordered_json::array();
	for (const auto& p : s.points) {
		points.push_back(vec2ToJson(p));
	}
	j["points"] = std::move(points);
	j["closed"] = s.closed;
	return true;
}

bool deserializePolygon(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPolygon s;
	if (auto it = j.find("points"); it != j.end() && it->is_array()) {
		s.points.reserve(it->size());
		for (const auto& p : *it) {
			s.points.push_back(vec2FromJson(p));
		}
	}
	s.closed = j.value("closed", s.closed);
	reg.emplace_or_replace<ecs::CPolygon>(e, std::move(s));
	return true;
}

bool serializeRegularPolygon(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CRegularPolygon>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CRegularPolygon>(e);
	j["cx"] = s.cx;
	j["cy"] = s.cy;
	j["radius"] = s.radius;
	j["sides"] = s.sides;
	j["rotationDegrees"] = s.rotationDegrees;
	return true;
}

bool deserializeRegularPolygon(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CRegularPolygon s;
	s.cx = j.value("cx", s.cx);
	s.cy = j.value("cy", s.cy);
	s.radius = j.value("radius", s.radius);
	s.sides = j.value("sides", s.sides);
	s.rotationDegrees = j.value("rotationDegrees", s.rotationDegrees);
	reg.emplace_or_replace<ecs::CRegularPolygon>(e, s);
	return true;
}

bool serializeStar(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CStar>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CStar>(e);
	j["cx"] = s.cx;
	j["cy"] = s.cy;
	j["radius"] = s.radius;
	j["innerRadius"] = s.innerRadius;
	j["points"] = s.points;
	j["rotationDegrees"] = s.rotationDegrees;
	return true;
}

bool deserializeStar(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CStar s;
	s.cx = j.value("cx", s.cx);
	s.cy = j.value("cy", s.cy);
	s.radius = j.value("radius", s.radius);
	s.innerRadius = j.value("innerRadius", s.innerRadius);
	s.points = j.value("points", s.points);
	s.rotationDegrees = j.value("rotationDegrees", s.rotationDegrees);
	reg.emplace_or_replace<ecs::CStar>(e, s);
	return true;
}

bool serializeArc(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CArc>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CArc>(e);
	j["cx"] = s.cx;
	j["cy"] = s.cy;
	j["rx"] = s.rx;
	j["ry"] = s.ry;
	if (s.isCircular()) {
		j["radius"] = s.rx;
	}
	j["startAngleDegrees"] = s.startAngleDegrees;
	j["endAngleDegrees"] = s.endAngleDegrees;
	j["pie"] = s.pie;
	return true;
}

bool deserializeArc(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CArc s;
	s.cx = j.value("cx", s.cx);
	s.cy = j.value("cy", s.cy);
	if (j.contains("rx") || j.contains("ry")) {
		s.rx = j.value("rx", j.value("radius", s.rx));
		s.ry = j.value("ry", j.value("radius", s.ry));
	} else {
		s.setRadius(j.value("radius", s.rx));
	}
	s.startAngleDegrees = j.value("startAngleDegrees", s.startAngleDegrees);
	s.endAngleDegrees = j.value("endAngleDegrees", s.endAngleDegrees);
	s.pie = j.value("pie", s.pie);
	reg.emplace_or_replace<ecs::CArc>(e, s);
	return true;
}

bool serializeSpline(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CSpline>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CSpline>(e);
	j["degree"] = s.degree;
	j["closed"] = s.closed;
	j["controlPoints"] = ordered_json::array();
	for (const auto& p : s.controlPoints) {
		j["controlPoints"].push_back({p.x, p.y});
	}
	j["knots"] = s.knots;
	if (!s.weights.empty()) {
		j["weights"] = s.weights;
	}
	if (!s.fitPoints.empty()) {
		j["fitPoints"] = ordered_json::array();
		for (const auto& p : s.fitPoints) {
			j["fitPoints"].push_back({p.x, p.y});
		}
	}
	return true;
}

bool deserializeSpline(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CSpline s;
	s.degree = j.value("degree", s.degree);
	s.closed = j.value("closed", s.closed);
	if (j.contains("controlPoints") && j["controlPoints"].is_array()) {
		for (const auto& p : j["controlPoints"]) {
			s.controlPoints.push_back(vec2FromJson(p));
		}
	}
	if (j.contains("knots") && j["knots"].is_array()) {
		for (const auto& k : j["knots"]) {
			s.knots.push_back(k.get<float>());
		}
	}
	if (j.contains("weights") && j["weights"].is_array()) {
		for (const auto& w : j["weights"]) {
			s.weights.push_back(w.get<float>());
		}
	}
	if (j.contains("fitPoints") && j["fitPoints"].is_array()) {
		for (const auto& p : j["fitPoints"]) {
			s.fitPoints.push_back(vec2FromJson(p));
		}
	}
	reg.emplace_or_replace<ecs::CSpline>(e, std::move(s));
	return true;
}

bool serializeRing(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CRing>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CRing>(e);
	j["cx"] = s.cx;
	j["cy"] = s.cy;
	j["outerRadius"] = s.outerRadius;
	j["innerRadius"] = s.innerRadius;
	return true;
}

bool deserializeRing(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CRing s;
	s.cx = j.value("cx", s.cx);
	s.cy = j.value("cy", s.cy);
	s.outerRadius = j.value("outerRadius", s.outerRadius);
	s.innerRadius = j.value("innerRadius", s.innerRadius);
	reg.emplace_or_replace<ecs::CRing>(e, s);
	return true;
}

glm::vec2 pathPointFrom(const ordered_json& cmd, const char* schemaKey, glm::vec2 fallback = {}) {
	if (cmd.contains(schemaKey)) {
		return vec2FromJson(cmd[schemaKey], fallback);
	}
	return fallback;
}

const char* pathCmdType(ecs::CPath::Cmd t) {
	switch (t) {
	case ecs::CPath::Cmd::MoveTo:
		return "move-to";
	case ecs::CPath::Cmd::LineTo:
		return "line-to";
	case ecs::CPath::Cmd::CubicTo:
		return "cubic-to";
	case ecs::CPath::Cmd::QuadTo:
		return "quad-to";
	case ecs::CPath::Cmd::Close:
		return "close";
	case ecs::CPath::Cmd::ArcTo:
		return "arc-to";
	}
	return "move-to";
}

bool serializePath(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPath>(e)) {
		return false;
	}
	const auto& path = reg.get<ecs::CPath>(e);
	auto commands = ordered_json::array();
	auto emit = [&](const ecs::CPath::Command& cmd) {
		ordered_json row;
		row["type"] = pathCmdType(cmd.type);
		switch (cmd.type) {
		case ecs::CPath::Cmd::MoveTo:
		case ecs::CPath::Cmd::LineTo:
			row["point"] = vec2ToJson(cmd.p);
			break;
		case ecs::CPath::Cmd::CubicTo:
			row["point"] = vec2ToJson(cmd.p);
			row["control1"] = vec2ToJson(cmd.c1);
			row["control2"] = vec2ToJson(cmd.c2);
			break;
		case ecs::CPath::Cmd::QuadTo:
			row["point"] = vec2ToJson(cmd.p);
			row["control1"] = vec2ToJson(cmd.c1);
			break;
		case ecs::CPath::Cmd::Close:
			break;
		case ecs::CPath::Cmd::ArcTo:
			row["point"] = vec2ToJson(cmd.p);
			row["radiusX"] = cmd.radii.x;
			row["radiusY"] = cmd.radii.y;
			row["xAxisRotationDegrees"] = cmd.xRotDeg;
			if (cmd.largeArc) {
				row["largeArc"] = true;
			}
			if (cmd.sweep) {
				row["sweep"] = true;
			}
			break;
		}
		commands.push_back(std::move(row));
	};
	for (const auto& cmd : path.commands) {
		emit(cmd);
	}
	j["commands"] = std::move(commands);
	if (path.evenOdd) {
		j["fillRule"] = "evenodd";
	}
	return true;
}

bool deserializePath(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPath path;
	if (j.contains("commands") && j["commands"].is_array()) {
		for (const auto& cmd : j["commands"]) {
			const std::string type = cmd.value("type", std::string("move-to"));
			ecs::CPath::Command row;
			if (type == "line-to") {
				row.type = ecs::CPath::Cmd::LineTo;
				row.p = pathPointFrom(cmd, "point");
			} else if (type == "cubic-to") {
				row.type = ecs::CPath::Cmd::CubicTo;
				row.p = pathPointFrom(cmd, "point");
				row.c1 = pathPointFrom(cmd, "control1");
				row.c2 = pathPointFrom(cmd, "control2");
			} else if (type == "quad-to") {
				row.type = ecs::CPath::Cmd::QuadTo;
				row.p = pathPointFrom(cmd, "point");
				row.c1 = pathPointFrom(cmd, "control1");
			} else if (type == "close") {
				row.type = ecs::CPath::Cmd::Close;
			} else if (type == "arc-to") {
				row.type = ecs::CPath::Cmd::ArcTo;
				row.p = pathPointFrom(cmd, "point");
				row.radii.x = cmd.value("radiusX", 0.f);
				row.radii.y = cmd.value("radiusY", 0.f);
				row.xRotDeg = cmd.value("xAxisRotationDegrees", 0.f);
				row.largeArc = cmd.value("largeArc", false);
				row.sweep = cmd.value("sweep", false);
			} else {
				row.type = ecs::CPath::Cmd::MoveTo;
				row.p = pathPointFrom(cmd, "point");
			}
			path.commands.push_back(row);
		}
	}
	path.evenOdd = j.value("fillRule", std::string("nonzero")) == "evenodd";
	reg.emplace_or_replace<ecs::CPath>(e, std::move(path));
	return true;
}

bool serializeCurve(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CCurve>(e)) {
		return false;
	}
	const auto& c = reg.get<ecs::CCurve>(e);
	auto points = ordered_json::array();
	for (const auto& p : c.points) {
		points.push_back(vec2ToJson(p));
	}
	j["points"] = std::move(points);
	j["interpolation"] = curve::interpId(c.interp);
	if (c.interp == ecs::CCurve::Interp::Bezier) {
		auto handles = ordered_json::array();
		for (const auto& h : c.handles) {
			handles.push_back({{"in", vec2ToJson(h.in)}, {"out", vec2ToJson(h.out)}});
		}
		j["handles"] = std::move(handles);
	}
	if (c.preset != ecs::CCurve::Preset::Custom || c.points.size() >= 2) {
		j["preset"] = curve::presetId(c.preset);
	}
	return true;
}

bool deserializeCurve(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CCurve c;
	if (j.contains("points") && j["points"].is_array()) {
		c.points.clear();
		for (const auto& p : j["points"]) {
			c.points.push_back(vec2FromJson(p));
		}
	}
	if (j.contains("interpolation") && j["interpolation"].is_string()) {
		c.interp = curve::interpFromId(j["interpolation"].get<std::string>());
	} else if (j.contains("interp") && j["interp"].is_string()) {
		c.interp = curve::interpFromId(j["interp"].get<std::string>());
	}
	if (j.contains("preset") && j["preset"].is_string()) {
		c.preset = curve::presetFromId(j["preset"].get<std::string>());
	}
	if (j.contains("handles") && j["handles"].is_array()) {
		c.handles.clear();
		for (const auto& h : j["handles"]) {
			ecs::CCurve::Handle hd;
			if (h.contains("in")) {
				hd.in = vec2FromJson(h["in"]);
			}
			if (h.contains("out")) {
				hd.out = vec2FromJson(h["out"]);
			}
			c.handles.push_back(hd);
		}
	}
	curve::ensureValid(c);
	reg.emplace_or_replace<ecs::CCurve>(e, std::move(c));
	return true;
}

// ---------------------------------------------------------------------------
// Paint and render state
// ---------------------------------------------------------------------------

bool serializeDrawStyle(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CDrawStyle>(e)) {
		return false;
	}
	const auto& d = reg.get<ecs::CDrawStyle>(e);
	j["fillRgba"] = colorToJson({d.fillR, d.fillG, d.fillB, d.fillA});
	j["strokeRgba"] = colorToJson({d.strokeR, d.strokeG, d.strokeB, d.strokeA});
	j["strokeWidth"] = d.strokeWidth;
	j["hasFill"] = d.hasFill;
	j["hasStroke"] = d.hasStroke;
	return true;
}

// CDrawStyle spans two wire components, so both codecs patch the same struct
// instead of replacing it - whichever key is read second must not wipe the first.
bool deserializeDrawStyle(entt::registry& reg, entt::entity e, const ordered_json& j) {
	auto& d = reg.get_or_emplace<ecs::CDrawStyle>(e);
	if (j.contains("fillRgba")) {
		const glm::vec4 fill = rgbaFromJson(j["fillRgba"], {d.fillR, d.fillG, d.fillB, d.fillA});
		d.fillR = fill.r;
		d.fillG = fill.g;
		d.fillB = fill.b;
		d.fillA = fill.a;
	}
	if (j.contains("strokeRgba")) {
		const glm::vec4 stroke =
			rgbaFromJson(j["strokeRgba"], {d.strokeR, d.strokeG, d.strokeB, d.strokeA});
		d.strokeR = stroke.r;
		d.strokeG = stroke.g;
		d.strokeB = stroke.b;
		d.strokeA = stroke.a;
	}
	d.strokeWidth = j.value("strokeWidth", d.strokeWidth);
	d.hasFill = j.value("hasFill", d.hasFill);
	d.hasStroke = j.value("hasStroke", d.hasStroke);
	return true;
}

/// Caps / joins / dash / vector-effect. Schema is `rig.paint.stroke_style`.
bool serializeStrokeStyle(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CDrawStyle>(e)) {
		return false;
	}
	const auto& d = reg.get<ecs::CDrawStyle>(e);
	const ecs::CDrawStyle plain;
	if (d.strokeCap == plain.strokeCap && d.strokeJoin == plain.strokeJoin &&
		d.miterLimit == plain.miterLimit && d.vectorEffect == plain.vectorEffect &&
		d.dashPattern.empty() && d.dashOffset == plain.dashOffset) {
		return false;
	}
	auto cap = [](ecs::CDrawStyle::StrokeCap c) {
		return c == ecs::CDrawStyle::StrokeCap::Square	? "square"
			   : c == ecs::CDrawStyle::StrokeCap::Round ? "round"
														: "butt";
	};
	auto join = [](ecs::CDrawStyle::StrokeJoin jn) {
		return jn == ecs::CDrawStyle::StrokeJoin::Bevel	  ? "bevel"
			   : jn == ecs::CDrawStyle::StrokeJoin::Round ? "round"
														  : "miter";
	};
	j["cap"] = cap(d.strokeCap);
	j["join"] = join(d.strokeJoin);
	if (d.miterLimit != 4.f) {
		j["miterLimit"] = d.miterLimit;
	}
	if (!d.dashPattern.empty()) {
		j["dash"] = d.dashPattern;
		j["dashOffset"] = d.dashOffset;
	}
	if (d.vectorEffect == ecs::CDrawStyle::VectorEffect::NonScalingStroke) {
		j["vectorEffect"] = "non-scaling-stroke";
	}
	return true;
}

bool serializeStrokeStyleLegacy(entt::registry&, entt::entity, ordered_json&) {
	return false;
}

bool deserializeStrokeStyle(entt::registry& reg, entt::entity e, const ordered_json& j) {
	auto& d = reg.get_or_emplace<ecs::CDrawStyle>(e);
	std::string cap = j.value("cap", std::string());
	if (cap.empty()) {
		cap = j.value("strokeCap", std::string("butt"));
	}
	if (cap == "Square" || cap == "square") {
		d.strokeCap = ecs::CDrawStyle::StrokeCap::Square;
	} else if (cap == "Round" || cap == "round") {
		d.strokeCap = ecs::CDrawStyle::StrokeCap::Round;
	} else {
		d.strokeCap = ecs::CDrawStyle::StrokeCap::Butt;
	}
	std::string join = j.value("join", std::string());
	if (join.empty()) {
		join = j.value("strokeJoin", std::string("miter"));
	}
	if (join == "Bevel" || join == "bevel") {
		d.strokeJoin = ecs::CDrawStyle::StrokeJoin::Bevel;
	} else if (join == "Round" || join == "round") {
		d.strokeJoin = ecs::CDrawStyle::StrokeJoin::Round;
	} else {
		d.strokeJoin = ecs::CDrawStyle::StrokeJoin::Miter;
	}
	d.miterLimit = j.value("miterLimit", d.miterLimit);
	if (j.contains("dash") && j["dash"].is_array()) {
		d.dashPattern = j["dash"].get<std::vector<float>>();
	} else if (j.contains("dashPattern") && j["dashPattern"].is_array()) {
		d.dashPattern = j["dashPattern"].get<std::vector<float>>();
	}
	d.dashOffset = j.value("dashOffset", d.dashOffset);
	d.vectorEffect = j.value("vectorEffect", std::string("none")) == "non-scaling-stroke"
						 ? ecs::CDrawStyle::VectorEffect::NonScalingStroke
						 : ecs::CDrawStyle::VectorEffect::None;
	return true;
}

bool serializeRenderVisibility(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CRenderVisibility>(e)) {
		return false;
	}
	const auto& v = reg.get<ecs::CRenderVisibility>(e);
	if (v.visible) {
		return false;
	}
	j["visible"] = false;
	return true;
}

bool deserializeRenderVisibility(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CRenderVisibility v;
	if (reg.all_of<ecs::CRenderVisibility>(e)) {
		v = reg.get<ecs::CRenderVisibility>(e);
	}
	v.visible = j.value("visible", v.visible);
	reg.emplace_or_replace<ecs::CRenderVisibility>(e, v);
	if (reg.all_of<ecs::CLayer>(e)) {
		reg.get<ecs::CLayer>(e).visible = v.visible;
	}
	return true;
}

bool serializeRenderBlend(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CRenderBlend>(e)) {
		return false;
	}
	const auto& b = reg.get<ecs::CRenderBlend>(e);
	const bool defaultMode = b.blendMode == 0;
	const bool defaultOp = b.opacity >= 0.999f;
	if (defaultMode && defaultOp) {
		return false;
	}
	if (!defaultMode) {
		j["blendMode"] = ecs::renderBlendToken(b.blendMode);
	}
	if (!defaultOp) {
		j["opacity"] = b.opacity;
	}
	return true;
}

bool deserializeRenderBlend(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CRenderBlend b;
	if (reg.all_of<ecs::CRenderBlend>(e)) {
		b = reg.get<ecs::CRenderBlend>(e);
	}
	if (j.contains("blendMode")) {
		if (j["blendMode"].is_string()) {
			b.blendMode = ecs::renderBlendFromToken(j["blendMode"].get<std::string>());
		} else if (j["blendMode"].is_number_integer()) {
			b.blendMode = j["blendMode"].get<int>();
		}
	}
	b.opacity = j.value("opacity", b.opacity);
	reg.emplace_or_replace<ecs::CRenderBlend>(e, b);
	return true;
}

bool serializeImageFit(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CImageFit>(e)) {
		return false;
	}
	const auto& f = reg.get<ecs::CImageFit>(e);
	const bool defaultFit = f.fit == ecs::CImageFit::Fit::Fill;
	const bool defaultPos =
		std::fabs(f.positionX - 0.5f) < 1e-6f && std::fabs(f.positionY - 0.5f) < 1e-6f;
	const bool defaultOff = std::fabs(f.offsetX) < 1e-6f && std::fabs(f.offsetY) < 1e-6f;
	const bool defaultScale = std::fabs(f.scale - 1.f) < 1e-6f;
	const bool defaultInsets = std::fabs(f.insetTop) < 1e-6f && std::fabs(f.insetRight) < 1e-6f &&
							   std::fabs(f.insetBottom) < 1e-6f && std::fabs(f.insetLeft) < 1e-6f;
	if (defaultFit && defaultPos && defaultOff && defaultScale && defaultInsets) {
		// Explicit empty object still marks the component present for hosts that care.
		return true;
	}
	if (!defaultFit) {
		j["fit"] = ecs::imageFitToken(f.fit);
	}
	if (std::fabs(f.positionX - 0.5f) >= 1e-6f) {
		j["positionX"] = f.positionX;
	}
	if (std::fabs(f.positionY - 0.5f) >= 1e-6f) {
		j["positionY"] = f.positionY;
	}
	if (std::fabs(f.offsetX) >= 1e-6f) {
		j["offsetX"] = f.offsetX;
	}
	if (std::fabs(f.offsetY) >= 1e-6f) {
		j["offsetY"] = f.offsetY;
	}
	if (!defaultScale) {
		j["scale"] = f.scale;
	}
	if (!defaultInsets) {
		if (std::fabs(f.insetTop - f.insetRight) < 1e-6f &&
			std::fabs(f.insetTop - f.insetBottom) < 1e-6f &&
			std::fabs(f.insetTop - f.insetLeft) < 1e-6f) {
			j["insets"] = f.insetTop;
		} else {
			j["insets"] =
				ordered_json::array({f.insetTop, f.insetRight, f.insetBottom, f.insetLeft});
		}
	}
	return true;
}

bool deserializeImageFit(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CImageFit f;
	if (reg.all_of<ecs::CImageFit>(e)) {
		f = reg.get<ecs::CImageFit>(e);
	}
	if (j.contains("fit") && j["fit"].is_string()) {
		f.fit = ecs::imageFitFromToken(j["fit"].get<std::string>());
	}
	f.positionX = j.value("positionX", f.positionX);
	f.positionY = j.value("positionY", f.positionY);
	f.offsetX = j.value("offsetX", f.offsetX);
	f.offsetY = j.value("offsetY", f.offsetY);
	f.scale = j.value("scale", f.scale);
	if (j.contains("insets")) {
		const auto& in = j["insets"];
		if (in.is_number()) {
			const float v = in.get<float>();
			f.insetTop = f.insetRight = f.insetBottom = f.insetLeft = v;
		} else if (in.is_array() && !in.empty()) {
			const auto n = in.size();
			f.insetTop = in[0].get<float>();
			f.insetRight = n > 1 ? in[1].get<float>() : f.insetTop;
			f.insetBottom = n > 2 ? in[2].get<float>() : f.insetTop;
			f.insetLeft = n > 3 ? in[3].get<float>() : f.insetRight;
		}
	}
	reg.emplace_or_replace<ecs::CImageFit>(e, f);
	return true;
}

bool serializePalette(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPalette>(e)) {
		return false;
	}
	const auto& p = reg.get<ecs::CPalette>(e);
	ordered_json colors = ordered_json::array();
	for (int i = 0; i < ecs::CPalette::kCount; ++i) {
		colors.push_back(vec4ToJson(p.colors[static_cast<size_t>(i)]));
	}
	j["colors"] = std::move(colors);
	return true;
}

bool deserializePalette(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPalette p =
		reg.all_of<ecs::CPalette>(e) ? reg.get<ecs::CPalette>(e) : ecs::CPalette::default16();
	if (j.contains("colors") && j["colors"].is_array()) {
		const size_t n = std::min(j["colors"].size(), static_cast<size_t>(ecs::CPalette::kCount));
		for (size_t i = 0; i < n; ++i) {
			p.colors[i] = vec4FromJson(j["colors"][i], p.colors[i]);
		}
	}
	reg.emplace_or_replace<ecs::CPalette>(e, p);
	return true;
}

bool serializePaletteShade(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPalette>(e)) {
		return false;
	}
	const auto& p = reg.get<ecs::CPalette>(e);
	ordered_json next = ordered_json::array();
	for (int i = 0; i < ecs::CPalette::kCount; ++i) {
		next.push_back(p.shadeNext[static_cast<size_t>(i)]);
	}
	j["shadeNext"] = std::move(next);
	return true;
}

bool deserializePaletteShade(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPalette p =
		reg.all_of<ecs::CPalette>(e) ? reg.get<ecs::CPalette>(e) : ecs::CPalette::default16();
	if (j.contains("shadeNext") && j["shadeNext"].is_array()) {
		const size_t n =
			std::min(j["shadeNext"].size(), static_cast<size_t>(ecs::CPalette::kCount));
		for (size_t i = 0; i < n; ++i) {
			p.shadeNext[i] = j["shadeNext"][i].get<int>();
		}
	}
	reg.emplace_or_replace<ecs::CPalette>(e, p);
	return true;
}

// ---------------------------------------------------------------------------
// Text, assets, code, editor marks
// ---------------------------------------------------------------------------

const char* assetKindName(ecs::CAssetRef::Kind k) {
	switch (k) {
	case ecs::CAssetRef::Kind::Image:
		return "image";
	case ecs::CAssetRef::Kind::Audio:
		return "audio";
	case ecs::CAssetRef::Kind::Video:
		return "video";
	case ecs::CAssetRef::Kind::Model:
		return "model";
	case ecs::CAssetRef::Kind::Font:
		return "font";
	case ecs::CAssetRef::Kind::Document:
		return "document";
	case ecs::CAssetRef::Kind::Preset:
		return "preset";
	case ecs::CAssetRef::Kind::Other:
		return "other";
	}
	return "other";
}

ecs::CAssetRef::Kind assetKindFromName(const std::string& name) {
	if (name == "image") {
		return ecs::CAssetRef::Kind::Image;
	}
	if (name == "audio") {
		return ecs::CAssetRef::Kind::Audio;
	}
	if (name == "video") {
		return ecs::CAssetRef::Kind::Video;
	}
	if (name == "model") {
		return ecs::CAssetRef::Kind::Model;
	}
	if (name == "font") {
		return ecs::CAssetRef::Kind::Font;
	}
	if (name == "document") {
		return ecs::CAssetRef::Kind::Document;
	}
	if (name == "preset") {
		return ecs::CAssetRef::Kind::Preset;
	}
	return ecs::CAssetRef::Kind::Other;
}

bool serializeAssetRef(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CAssetRef>(e)) {
		return false;
	}
	const auto& a = reg.get<ecs::CAssetRef>(e);
	j["kind"] = assetKindName(a.kind);
	j["path"] = a.path;
	if (a.loop) {
		j["loop"] = true;
	}
	return true;
}

bool deserializeAssetRef(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CAssetRef a;
	a.kind = assetKindFromName(j.value("kind", std::string("other")));
	a.path = j.value("path", a.path);
	a.loop = j.value("loop", a.loop);
	reg.emplace_or_replace<ecs::CAssetRef>(e, std::move(a));
	return true;
}

bool serializeCode(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CCode>(e)) {
		return false;
	}
	const auto& c = reg.get<ecs::CCode>(e);
	j["text"] = c.text;
	if (!c.language.empty()) {
		j["language"] = c.language;
	}
	if (c.readOnly) {
		j["readOnly"] = true;
	}
	return true;
}

bool deserializeCode(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CCode c;
	if (reg.all_of<ecs::CCode>(e)) {
		const auto& prev = reg.get<ecs::CCode>(e);
		c.name = prev.name;
		c.order = prev.order;
	}
	c.text = j.value("text", std::string());
	c.language = j.value("language", std::string());
	c.readOnly = j.value("readOnly", false);
	reg.emplace_or_replace<ecs::CCode>(e, std::move(c));
	return true;
}

bool serializeText(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CText>(e)) {
		return false;
	}
	const auto& t = reg.get<ecs::CText>(e);
	j["text"] = t.text;
	if (t.font != entt::null) {
		j["font"] = entityIdString(t.font);
	}
	j["fontSize"] = t.fontSize;
	if (!t.axes.empty()) {
		auto axes = ordered_json::array();
		for (const auto& ax : t.axes) {
			axes.push_back(ordered_json{{"tag", ax.tag}, {"value", ax.value}});
		}
		j["axes"] = std::move(axes);
	}
	if (!t.features.empty()) {
		j["features"] = t.features;
	}
	if (!t.useKerning) {
		j["useKerning"] = false;
	}
	if (t.tracking != 0.f) {
		j["tracking"] = t.tracking;
	}
	if (t.underline) {
		j["underline"] = true;
	}
	if (t.strikeThrough) {
		j["strikeThrough"] = true;
	}
	if (t.anchor != ecs::CText::Anchor::Start) {
		j["anchor"] = t.anchor == ecs::CText::Anchor::Middle ? "middle" : "end";
	}
	if (t.writingMode != ecs::CText::WritingMode::HorizontalTb) {
		j["writingMode"] =
			t.writingMode == ecs::CText::WritingMode::VerticalRl ? "vertical-rl" : "vertical-lr";
	}
	if (t.direction == ecs::CText::Direction::Rtl) {
		j["direction"] = "rtl";
	}
	if (t.baseline != ecs::CText::Baseline::Auto) {
		const char* b = "auto";
		switch (t.baseline) {
		case ecs::CText::Baseline::Alphabetic:
			b = "alphabetic";
			break;
		case ecs::CText::Baseline::Middle:
			b = "middle";
			break;
		case ecs::CText::Baseline::Hanging:
			b = "hanging";
			break;
		case ecs::CText::Baseline::Ideographic:
			b = "ideographic";
			break;
		case ecs::CText::Baseline::Central:
			b = "central";
			break;
		default:
			break;
		}
		j["baseline"] = b;
	}
	if (!t.placements.empty()) {
		auto rows = ordered_json::array();
		for (const auto& p : t.placements) {
			ordered_json row;
			row["index"] = p.index;
			if (p.hasX) {
				row["x"] = p.x;
			}
			if (p.hasY) {
				row["y"] = p.y;
			}
			if (p.dx != 0.f) {
				row["dx"] = p.dx;
			}
			if (p.dy != 0.f) {
				row["dy"] = p.dy;
			}
			if (p.rotateDegrees != 0.f) {
				row["rotateDegrees"] = p.rotateDegrees;
			}
			rows.push_back(std::move(row));
		}
		j["placements"] = std::move(rows);
	}
	return true;
}

bool deserializeText(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CText t;
	t.text = j.value("text", t.text);
	if (j.contains("font") && j["font"].is_string()) {
		t.font = entityIdFromString(j["font"].get<std::string>());
	} else {
		t.font = entt::null;
	}
	t.fontSize = j.value("fontSize", t.fontSize);
	if (j.contains("axes") && j["axes"].is_array()) {
		for (const auto& ax : j["axes"]) {
			ecs::FontAxisValue row;
			row.tag = ax.value("tag", 0u);
			row.value = ax.value("value", 0.f);
			t.axes.push_back(row);
		}
	}
	t.features = j.value("features", t.features);
	t.useKerning = j.value("useKerning", t.useKerning);
	t.tracking = j.value("tracking", t.tracking);
	t.underline = j.value("underline", false);
	t.strikeThrough = j.value("strikeThrough", false);
	{
		const std::string a = j.value("anchor", std::string("start"));
		t.anchor = a == "middle" ? ecs::CText::Anchor::Middle
				   : a == "end"	 ? ecs::CText::Anchor::End
								 : ecs::CText::Anchor::Start;
		const std::string wm = j.value("writingMode", std::string("horizontal-tb"));
		t.writingMode = wm == "vertical-rl"	  ? ecs::CText::WritingMode::VerticalRl
						: wm == "vertical-lr" ? ecs::CText::WritingMode::VerticalLr
											  : ecs::CText::WritingMode::HorizontalTb;
		t.direction = j.value("direction", std::string("ltr")) == "rtl"
						  ? ecs::CText::Direction::Rtl
						  : ecs::CText::Direction::Ltr;
		const std::string b = j.value("baseline", std::string("auto"));
		t.baseline = b == "alphabetic"	  ? ecs::CText::Baseline::Alphabetic
					 : b == "middle"	  ? ecs::CText::Baseline::Middle
					 : b == "hanging"	  ? ecs::CText::Baseline::Hanging
					 : b == "ideographic" ? ecs::CText::Baseline::Ideographic
					 : b == "central"	  ? ecs::CText::Baseline::Central
										  : ecs::CText::Baseline::Auto;
	}
	if (j.contains("placements") && j["placements"].is_array()) {
		for (const auto& row : j["placements"]) {
			ecs::CText::Placement p;
			p.index = row.value("index", 0);
			if (row.contains("x")) {
				p.hasX = true;
				p.x = row.value("x", 0.f);
			}
			if (row.contains("y")) {
				p.hasY = true;
				p.y = row.value("y", 0.f);
			}
			p.dx = row.value("dx", 0.f);
			p.dy = row.value("dy", 0.f);
			p.rotateDegrees = row.value("rotateDegrees", 0.f);
			t.placements.push_back(p);
		}
	}
	reg.emplace_or_replace<ecs::CText>(e, std::move(t));
	return true;
}

void remapTextFont(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CText>()) {
		remapEntityField(reg.get<ecs::CText>(entity).font, idMap);
	}
}

bool serializeTextPath(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CTextPath>(e)) {
		return false;
	}
	const auto& t = reg.get<ecs::CTextPath>(e);
	if (t.path == entt::null) {
		return false;
	}
	j["path"] = entityIdString(t.path);
	if (t.startOffset != 0.f) {
		j["startOffset"] = t.startOffset;
	}
	if (t.startOffsetMode == ecs::CTextPath::OffsetMode::Ratio) {
		j["startOffsetMode"] = "ratio";
	}
	if (t.method == ecs::CTextPath::Method::Stretch) {
		j["method"] = "stretch";
	}
	if (t.spacing == ecs::CTextPath::Spacing::Auto) {
		j["spacing"] = "auto";
	}
	if (t.side == ecs::CTextPath::Side::Right) {
		j["side"] = "right";
	}
	return true;
}

bool deserializeTextPath(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CTextPath t;
	t.path = readEntityRef(j, "path");
	t.startOffset = j.value("startOffset", 0.f);
	t.startOffsetMode = j.value("startOffsetMode", std::string("length")) == "ratio"
							? ecs::CTextPath::OffsetMode::Ratio
							: ecs::CTextPath::OffsetMode::Length;
	t.method = j.value("method", std::string("align")) == "stretch"
				   ? ecs::CTextPath::Method::Stretch
				   : ecs::CTextPath::Method::Align;
	t.spacing = j.value("spacing", std::string("exact")) == "auto" ? ecs::CTextPath::Spacing::Auto
																   : ecs::CTextPath::Spacing::Exact;
	t.side = j.value("side", std::string("left")) == "right" ? ecs::CTextPath::Side::Right
															 : ecs::CTextPath::Side::Left;
	reg.emplace_or_replace<ecs::CTextPath>(e, t);
	return true;
}

void remapTextPath(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CTextPath>()) {
		remapEntityField(reg.get<ecs::CTextPath>(entity).path, idMap);
	}
}

bool serializeFontFace(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CFontFace>(e)) {
		return false;
	}
	const auto& f = reg.get<ecs::CFontFace>(e);
	j["family"] = f.family;
	if (f.asset != entt::null) {
		j["asset"] = entityIdString(f.asset);
	}
	if (f.weight != 400.f) {
		j["weight"] = f.weight;
	}
	if (f.style == ecs::CFontFace::Style::Italic) {
		j["style"] = "italic";
	}
	return true;
}

bool deserializeFontFace(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CFontFace f;
	f.family = j.value("family", f.family);
	f.asset = readEntityRef(j, "asset");
	f.weight = j.value("weight", f.weight);
	f.style = j.value("style", std::string("normal")) == "italic" ? ecs::CFontFace::Style::Italic
																  : ecs::CFontFace::Style::Normal;
	reg.emplace_or_replace<ecs::CFontFace>(e, std::move(f));
	return true;
}

void remapFontFace(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CFontFace>()) {
		remapEntityField(reg.get<ecs::CFontFace>(entity).asset, idMap);
	}
}

bool serializeGuide(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CGuide>(e)) {
		return false;
	}
	const auto& g = reg.get<ecs::CGuide>(e);
	j["position"] = g.position;
	j["vertical"] = g.vertical;
	j["color"] = vec4ToJson(g.color);
	return true;
}

bool deserializeGuide(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CGuide g{};
	g.position = j.value("position", 0.0f);
	g.vertical = j.value("vertical", false);
	if (j.contains("color")) {
		g.color = vec4FromJson(j["color"], g.color);
	}
	reg.emplace_or_replace<ecs::CGuide>(e, g);
	return true;
}

} // namespace

namespace project {

void registerComponentSerializers(ComponentSerializerRegistry& registry) {
	using project::addBoolMemberSerializer;
	using project::addMarkerSerializer;
	using project::addSerializer;

	// Contract schemas where one exists; x.rigkit.* where the concept is ours.
	addSerializer<ecs::CTransform>(registry, "Transform", "rig.spatial.transform",
								   serializeTransform, deserializeTransform);
	addSerializer<ecs::CSpatialFrame>(registry, "SpatialFrame", "rig.spatial.frame",
									  serializeSpatialFrame, deserializeSpatialFrame);
	addSerializer<ecs::CAnchor>(registry, "Anchor", "rig.spatial.anchor", serializeAnchor,
								deserializeAnchor);
	addSerializer<ecs::CRelationship>(registry, "Relationship", "rig.spatial.relationship",
									  serializeRelationship, deserializeRelationship);
	addMarkerSerializer<ecs::CGroup>(registry, "Group", "rig.spatial.group");
	addSerializer<ecs::CLayer>(registry, "Layer", "rig.spatial.layer", serializeLayer,
							   deserializeLayer);
	addSerializer<ecs::CLayer>(registry, "LayerVisible", "x.rigkit.layer_visible",
							   serializeLayerVisible, deserializeLayerVisible);
	addSerializer<ecs::CTags>(registry, "Tags", "rig.meta.tags", serializeTags, deserializeTags);
	addSerializer<ecs::CInstance>(
		registry, "Instance", "rig.spatial.instance", serializeInstance, deserializeInstance,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapInstance(reg, idMap); });
	addSerializer<ecs::COrbitDrive>(registry, "OrbitDrive", "x.rigkit.orbit_drive",
									serializeOrbitDrive, deserializeOrbitDrive);

	addSerializer<ecs::CRectangle>(registry, "Rectangle", "rig.geometry.rectangle",
								   serializeRectangle, deserializeRectangle);
	addSerializer<ecs::CEllipse>(registry, "Ellipse", "rig.geometry.ellipse", serializeEllipse,
								 deserializeEllipse);
	addSerializer<ecs::CLine>(registry, "Line", "rig.geometry.line", serializeLine,
							  deserializeLine);
	addSerializer<ecs::CPolygon>(registry, "Polygon", "rig.geometry.polygon", serializePolygon,
								 deserializePolygon);
	addSerializer<ecs::CRegularPolygon>(registry, "RegularPolygon", "rig.geometry.regular_polygon",
										serializeRegularPolygon, deserializeRegularPolygon);
	addSerializer<ecs::CStar>(registry, "Star", "rig.geometry.star", serializeStar,
							  deserializeStar);
	addSerializer<ecs::CArc>(registry, "Arc", "rig.geometry.arc", serializeArc, deserializeArc);
	addSerializer<ecs::CSpline>(registry, "Spline", "rig.geometry.spline", serializeSpline,
								deserializeSpline);
	addSerializer<ecs::CRing>(registry, "Ring", "rig.geometry.ring", serializeRing,
							  deserializeRing);
	addSerializer<ecs::CPath>(registry, "Path", "rig.geometry.path", serializePath,
							  deserializePath);
	addSerializer<ecs::CCurve>(registry, "Curve", "rig.anim.curve", serializeCurve,
							   deserializeCurve);

	addSerializer<ecs::CDrawStyle>(registry, "DrawStyle", "rig.paint.fill_stroke",
								   serializeDrawStyle, deserializeDrawStyle);
	addSerializer<ecs::CDrawStyle>(registry, "StrokeStyle", "rig.paint.stroke_style",
								   serializeStrokeStyle, deserializeStrokeStyle);
	addSerializer<ecs::CDrawStyle>(registry, "StrokeStyleLegacy", "x.rigkit.stroke_style",
								   serializeStrokeStyleLegacy, deserializeStrokeStyle);
	addSerializer<ecs::CRenderVisibility>(registry, "RenderVisibility", "rig.render.visibility",
										  serializeRenderVisibility, deserializeRenderVisibility);
	addSerializer<ecs::CRenderBlend>(registry, "RenderBlend", "rig.render.blend",
									 serializeRenderBlend, deserializeRenderBlend);
	addSerializer<ecs::CImageFit>(registry, "ImageFit", "rig.render.image_fit", serializeImageFit,
								  deserializeImageFit);
	addSerializer<ecs::CPalette>(registry, "Palette", "rig.pixel.palette", serializePalette,
								 deserializePalette);
	addSerializer<ecs::CPalette>(registry, "PaletteShade", "x.rigkit.palette_shade",
								 serializePaletteShade, deserializePaletteShade);

	addSerializer<ecs::CText>(
		registry, "Text", "rig.media.text", serializeText, deserializeText,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapTextFont(reg, idMap); });
	addSerializer<ecs::CTextPath>(
		registry, "TextPath", "rig.media.text_path", serializeTextPath, deserializeTextPath,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapTextPath(reg, idMap); });
	addSerializer<ecs::CFontFace>(
		registry, "FontFace", "rig.media.font_face", serializeFontFace, deserializeFontFace,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapFontFace(reg, idMap); });
	addSerializer<ecs::CAssetRef>(registry, "AssetRef", "rig.media.asset_ref", serializeAssetRef,
								  deserializeAssetRef);
	addSerializer<ecs::CCode>(registry, "Code", "rig.media.code", serializeCode, deserializeCode);

	addBoolMemberSerializer<ecs::CSelectable, &ecs::CSelectable::enabled>(
		registry, "Selectable", "rig.interact.selectable", "enabled");
	// No Contract schema covers guides yet, so they travel as a host extension.
	addSerializer<ecs::CGuide>(registry, "Guide", "x.rigkit.guide", serializeGuide,
							   deserializeGuide);
}

} // namespace project
} // namespace rigkit
