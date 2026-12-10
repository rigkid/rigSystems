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

void writeMeshEdges(ordered_json& j, const std::vector<ecs::MeshEdge>& edges) {
	if (edges.empty()) {
		return;
	}
	j["edges"] = ordered_json::array();
	for (const auto& e : edges) {
		const ecs::MeshEdge n = ecs::meshEdge(e.a, e.b);
		j["edges"].push_back(ordered_json{{"a", n.a}, {"b", n.b}});
	}
}

void readMeshEdges(const ordered_json& j, std::vector<ecs::MeshEdge>& edges) {
	edges.clear();
	if (!j.contains("edges") || !j["edges"].is_array()) {
		return;
	}
	for (const auto& item : j["edges"]) {
		if (!item.is_object()) {
			continue;
		}
		edges.push_back(ecs::meshEdge(item.value("a", 0u), item.value("b", 0u)));
	}
}
bool serializeCamera(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CCamera>(e)) {
		return false;
	}
	const auto& c = reg.get<ecs::CCamera>(e);
	j["active"] = c.active;
	j["projection"] =
		(c.projection == ecs::CCamera::Projection::Orthographic) ? "orthographic" : "perspective";
	j["fovYDegrees"] = c.fovYDegrees;
	j["orthoHeight"] = c.orthoHeight;
	j["nearClip"] = c.nearClip;
	j["farClip"] = c.farClip;
	j["aspect"] = c.aspect;
	return true;
}

bool deserializeCamera(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CCamera c;
	c.active = j.value("active", c.active);
	c.projection = (j.value("projection", std::string("perspective")) == "orthographic")
					   ? ecs::CCamera::Projection::Orthographic
					   : ecs::CCamera::Projection::Perspective;
	c.fovYDegrees = j.value("fovYDegrees", c.fovYDegrees);
	c.orthoHeight = j.value("orthoHeight", c.orthoHeight);
	c.nearClip = j.value("nearClip", c.nearClip);
	c.farClip = j.value("farClip", c.farClip);
	c.aspect = j.value("aspect", c.aspect);
	reg.emplace_or_replace<ecs::CCamera>(e, c);
	return true;
}

const char* lightTypeString(ecs::CLight::Type type) {
	switch (type) {
	case ecs::CLight::Type::Point:
		return "point";
	case ecs::CLight::Type::Spot:
		return "spot";
	case ecs::CLight::Type::Directional:
	default:
		return "directional";
	}
}

ecs::CLight::Type lightTypeFromString(const std::string& type) {
	if (type == "point") {
		return ecs::CLight::Type::Point;
	}
	if (type == "spot") {
		return ecs::CLight::Type::Spot;
	}
	return ecs::CLight::Type::Directional;
}

bool serializeLight(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CLight>(e)) {
		return false;
	}
	const auto& l = reg.get<ecs::CLight>(e);
	j["enabled"] = l.enabled;
	j["type"] = lightTypeString(l.type);
	j["rgb"] = rgbToJson({l.colorR, l.colorG, l.colorB});
	j["intensity"] = l.intensity;
	j["ambient"] = l.ambient;
	j["banded"] = l.banded;
	j["bands"] = l.bands;
	if (l.range > 0.f) {
		j["range"] = l.range;
	}
	if (l.type == ecs::CLight::Type::Spot) {
		if (l.innerConeDegrees != 0.f) {
			j["innerConeDegrees"] = l.innerConeDegrees;
		}
		j["outerConeDegrees"] = l.outerConeDegrees;
	}
	return true;
}

bool deserializeLight(entt::registry& reg, entt::entity e, const ordered_json& j) {
	auto& l = reg.get_or_emplace<ecs::CLight>(e);
	l.enabled = j.value("enabled", l.enabled);
	l.type = lightTypeFromString(j.value("type", std::string("directional")));
	if (j.contains("rgb")) {
		const glm::vec3 rgb = rgbFromJson(j["rgb"], {l.colorR, l.colorG, l.colorB});
		l.colorR = rgb.r;
		l.colorG = rgb.g;
		l.colorB = rgb.b;
	}
	l.intensity = j.value("intensity", l.intensity);
	l.ambient = j.value("ambient", l.ambient);
	l.banded = j.value("banded", l.banded);
	l.bands = j.value("bands", l.bands);
	l.range = j.value("range", l.range);
	l.innerConeDegrees = j.value("innerConeDegrees", l.innerConeDegrees);
	l.outerConeDegrees = j.value("outerConeDegrees", l.outerConeDegrees);
	return true;
}

/// Dither is a Kit shading choice with no Contract field, and the light schema
/// admits no extras, so it travels beside the light rather than inside it.
bool serializeLightShading(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CLight>(e)) {
		return false;
	}
	const auto& l = reg.get<ecs::CLight>(e);
	if (!l.dither) {
		return false;
	}
	j["dither"] = l.dither;
	return true;
}

bool deserializeLightShading(entt::registry& reg, entt::entity e, const ordered_json& j) {
	auto& l = reg.get_or_emplace<ecs::CLight>(e);
	l.dither = j.value("dither", l.dither);
	return true;
}

bool serializeEnvironment(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CRenderEnvironment>(e)) {
		return false;
	}
	const auto& env = reg.get<ecs::CRenderEnvironment>(e);
	if (env.hdri == entt::null) {
		j["hdri"] = nullptr;
	} else {
		j["hdri"] = entityIdString(env.hdri);
	}
	if (env.intensity != 1.f) {
		j["intensity"] = env.intensity;
	}
	return true;
}

bool deserializeEnvironment(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CRenderEnvironment env;
	if (j.contains("hdri") && j["hdri"].is_string()) {
		env.hdri = entityIdFromString(j["hdri"].get<std::string>());
	}
	env.intensity = j.value("intensity", 1.f);
	reg.emplace_or_replace<ecs::CRenderEnvironment>(e, env);
	return true;
}

void remapEnvironment(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CRenderEnvironment>()) {
		auto& env = reg.get<ecs::CRenderEnvironment>(entity);
		if (env.hdri == entt::null) {
			continue;
		}
		const auto it = idMap.find(static_cast<std::uint32_t>(env.hdri));
		env.hdri = (it != idMap.end()) ? it->second : entt::null;
	}
}

std::unordered_map<entt::entity, std::string> gPendingMaterialAlbedo;

bool serializeRenderMaterial(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CRenderMaterial>(e)) {
		return false;
	}
	const auto& m = reg.get<ecs::CRenderMaterial>(e);
	if (m.albedoR != 1.f || m.albedoG != 1.f || m.albedoB != 1.f) {
		j["albedoRgb"] = rgbToJson({m.albedoR, m.albedoG, m.albedoB});
	}
	if (m.albedoMap != entt::null) {
		j["albedoMap"] = entityIdString(m.albedoMap);
	}
	if (m.metallic != 0.f) {
		j["metallic"] = m.metallic;
	}
	if (m.roughness != 1.f) {
		j["roughness"] = m.roughness;
	}
	if (m.emissiveR != 0.f || m.emissiveG != 0.f || m.emissiveB != 0.f) {
		j["emissive"] = rgbToJson({m.emissiveR, m.emissiveG, m.emissiveB});
	}
	return true;
}

bool deserializeRenderMaterial(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CRenderMaterial m;
	if (j.contains("albedoRgb")) {
		const glm::vec3 albedo = rgbFromJson(j["albedoRgb"], {1.f, 1.f, 1.f});
		m.albedoR = albedo.r;
		m.albedoG = albedo.g;
		m.albedoB = albedo.b;
	}
	if (j.contains("albedoMap") && j["albedoMap"].is_string()) {
		const auto id = j["albedoMap"].get<std::string>();
		m.albedoMap = entityIdFromString(id);
		if (m.albedoMap == entt::null && !id.empty()) {
			gPendingMaterialAlbedo[e] = id;
		}
	}
	m.metallic = j.value("metallic", m.metallic);
	m.roughness = j.value("roughness", m.roughness);
	if (j.contains("emissive")) {
		const glm::vec3 emissive = rgbFromJson(j["emissive"], {0.f, 0.f, 0.f});
		m.emissiveR = emissive.r;
		m.emissiveG = emissive.g;
		m.emissiveB = emissive.b;
	}
	reg.emplace_or_replace<ecs::CRenderMaterial>(e, m);
	return true;
}

void remapRenderMaterial(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CRenderMaterial>()) {
		auto& m = reg.get<ecs::CRenderMaterial>(entity);
		if (m.albedoMap == entt::null) {
			continue;
		}
		const auto it = idMap.find(static_cast<std::uint32_t>(m.albedoMap));
		m.albedoMap = (it != idMap.end()) ? it->second : entt::null;
	}
}

void resolveRenderMaterial(
	entt::registry& reg, const std::unordered_map<std::string, entt::entity>& entityByDocumentId) {
	for (auto it = gPendingMaterialAlbedo.begin(); it != gPendingMaterialAlbedo.end();) {
		if (!reg.valid(it->first) || !reg.all_of<ecs::CRenderMaterial>(it->first)) {
			it = gPendingMaterialAlbedo.erase(it);
			continue;
		}
		const auto found = entityByDocumentId.find(it->second);
		if (found != entityByDocumentId.end()) {
			reg.get<ecs::CRenderMaterial>(it->first).albedoMap = found->second;
		}
		it = gPendingMaterialAlbedo.erase(it);
	}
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

bool serializeIndexedAtlas(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CIndexedAtlas>(e)) {
		return false;
	}
	const auto& a = reg.get<ecs::CIndexedAtlas>(e);
	j["width"] = a.width;
	j["height"] = a.height;
	j["indices"] = a.indices;
	return true;
}

bool deserializeIndexedAtlas(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CIndexedAtlas a;
	a.width = j.value("width", a.width);
	a.height = j.value("height", a.height);
	if (j.contains("indices") && j["indices"].is_array()) {
		a.indices = j["indices"].get<std::vector<uint8_t>>();
	} else {
		a.resize(a.width, a.height, 0);
	}
	reg.emplace_or_replace<ecs::CIndexedAtlas>(e, a);
	return true;
}

bool serializeFaceSelection(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CFaceSelection>(e)) {
		return false;
	}
	j["faces"] = reg.get<ecs::CFaceSelection>(e).faces;
	return true;
}

bool deserializeFaceSelection(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CFaceSelection s;
	if (j.contains("faces") && j["faces"].is_array()) {
		s.faces = j["faces"].get<std::vector<uint32_t>>();
	}
	reg.emplace_or_replace<ecs::CFaceSelection>(e, s);
	return true;
}

bool serializeEdgeSelection(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CEdgeSelection>(e)) {
		return false;
	}
	writeMeshEdges(j, reg.get<ecs::CEdgeSelection>(e).edges);
	return true;
}

bool deserializeEdgeSelection(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CEdgeSelection s;
	readMeshEdges(j, s.edges);
	reg.emplace_or_replace<ecs::CEdgeSelection>(e, std::move(s));
	return true;
}

const char* strokeCapName(ecs::CDrawStyle::StrokeCap cap) {
	switch (cap) {
	case ecs::CDrawStyle::StrokeCap::Butt:
		return "Butt";
	case ecs::CDrawStyle::StrokeCap::Square:
		return "Square";
	case ecs::CDrawStyle::StrokeCap::Round:
		return "Round";
	}
	return "Butt";
}

ecs::CDrawStyle::StrokeCap strokeCapFromName(const std::string& name) {
	if (name == "Square") {
		return ecs::CDrawStyle::StrokeCap::Square;
	}
	if (name == "Round") {
		return ecs::CDrawStyle::StrokeCap::Round;
	}
	return ecs::CDrawStyle::StrokeCap::Butt;
}

const char* strokeJoinName(ecs::CDrawStyle::StrokeJoin join) {
	switch (join) {
	case ecs::CDrawStyle::StrokeJoin::Miter:
		return "Miter";
	case ecs::CDrawStyle::StrokeJoin::Bevel:
		return "Bevel";
	case ecs::CDrawStyle::StrokeJoin::Round:
		return "Round";
	}
	return "Miter";
}

ecs::CDrawStyle::StrokeJoin strokeJoinFromName(const std::string& name) {
	if (name == "Bevel") {
		return ecs::CDrawStyle::StrokeJoin::Bevel;
	}
	if (name == "Round") {
		return ecs::CDrawStyle::StrokeJoin::Round;
	}
	return ecs::CDrawStyle::StrokeJoin::Miter;
}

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

bool deserializeLayerVisible(entt::registry& reg, entt::entity e, const ordered_json& j) {
	auto& l = reg.get_or_emplace<ecs::CLayer>(e);
	l.visible = j.value("visible", l.visible);
	return true;
}

} // namespace

namespace project {
namespace serializers_detail {

void registerRenderSceneSerializers(ComponentSerializerRegistry& registry) {
	using project::addBoolMemberSerializer;
	using project::addMarkerSerializer;
	using project::addSerializer;
	using project::EntityIdMap;

	// Contract schemas where one exists; x.rigkit.* where the concept is ours.
	addSerializer<ecs::CRelationship>(registry, "Relationship", "rig.spatial.relationship",
									  serializeRelationship, deserializeRelationship);
	addMarkerSerializer<ecs::CGroup>(registry, "Group", "rig.spatial.group");
	addSerializer<ecs::CCamera>(registry, "Camera", "rig.spatial.camera", serializeCamera,
								deserializeCamera);
	addBoolMemberSerializer<ecs::CSelectable, &ecs::CSelectable::enabled>(
		registry, "Selectable", "rig.interact.selectable", "enabled");
	addSerializer<ecs::CDrawStyle>(registry, "DrawStyle", "rig.paint.fill_stroke",
								   serializeDrawStyle, deserializeDrawStyle);
	addSerializer<ecs::CLight>(registry, "Light", "rig.render.light", serializeLight,
							   deserializeLight);
	addSerializer<ecs::CRenderEnvironment>(registry, "RenderEnvironment", "rig.render.environment",
										   serializeEnvironment, deserializeEnvironment,
										   remapEnvironment);
	addSerializer<ecs::CRenderMaterial>(registry, "RenderMaterial", "rig.render.material",
										serializeRenderMaterial, deserializeRenderMaterial,
										remapRenderMaterial, {}, resolveRenderMaterial);
	addSerializer<ecs::CDrawStyle>(registry, "StrokeStyle", "rig.paint.stroke_style",
								   serializeStrokeStyle, deserializeStrokeStyle);
	addSerializer<ecs::CDrawStyle>(registry, "StrokeStyleLegacy", "x.rigkit.stroke_style",
								   serializeStrokeStyleLegacy, deserializeStrokeStyle);
	addSerializer<ecs::CLight>(registry, "LightShading", "x.rigkit.light_shading",
							   serializeLightShading, deserializeLightShading);
	addSerializer<ecs::CPath>(registry, "Path", "rig.geometry.path", serializePath,
							  deserializePath);
	addSerializer<ecs::CLayer>(registry, "Layer", "rig.spatial.layer", serializeLayer,
							   deserializeLayer);
	addSerializer<ecs::CLayer>(registry, "LayerVisible", "x.rigkit.layer_visible",
							   serializeLayerVisible, deserializeLayerVisible);
	addSerializer<ecs::CTags>(registry, "Tags", "rig.meta.tags", serializeTags, deserializeTags);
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
	// No Contract schema covers these yet, so they travel as host extensions.
	addSerializer<ecs::CGuide>(registry, "Guide", "x.rigkit.guide", serializeGuide,
							   deserializeGuide);
	addSerializer<ecs::CIndexedAtlas>(registry, "IndexedAtlas", "x.rigkit.indexed_atlas",
									  serializeIndexedAtlas, deserializeIndexedAtlas);
	addSerializer<ecs::CFaceSelection>(registry, "FaceSelection", "x.rigkit.face_selection",
									   serializeFaceSelection, deserializeFaceSelection);
	addSerializer<ecs::CEdgeSelection>(registry, "EdgeSelection", "x.rigkit.edge_selection",
									   serializeEdgeSelection, deserializeEdgeSelection);
}

} // namespace serializers_detail
} // namespace project
} // namespace rigkit
