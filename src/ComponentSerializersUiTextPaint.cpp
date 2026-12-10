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

template <typename T>
T readUiToken(const ordered_json& j, const char* key, T fallback,
			  T (*fromToken)(const std::string&)) {
	if (!j.contains(key) || !j[key].is_string()) {
		return fallback;
	}
	return fromToken(j[key].get<std::string>());
}

bool serializeUiPanel(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CUiPanel>(e)) {
		return false;
	}
	const auto& p = reg.get<ecs::CUiPanel>(e);
	if (!p.role.empty()) {
		j["role"] = p.role;
	}
	if (p.surface != ecs::CUiPanel::Surface::Tool) {
		j["surface"] = ecs::uiSurfaceToken(p.surface);
	}
	j["order"] = p.order;
	j["visible"] = p.visible;
	j["preferredWidth"] = p.preferredWidth;
	j["preferredHeight"] = p.preferredHeight;
	return true;
}

bool deserializeUiPanel(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CUiPanel p;
	p.role = j.value("role", p.role);
	p.surface = readUiToken(j, "surface", p.surface, ecs::uiSurfaceFromToken);
	p.order = j.value("order", p.order);
	p.visible = j.value("visible", p.visible);
	p.preferredWidth = j.value("preferredWidth", p.preferredWidth);
	p.preferredHeight = j.value("preferredHeight", p.preferredHeight);
	reg.emplace_or_replace<ecs::CUiPanel>(e, std::move(p));
	return true;
}

bool serializeUiGroup(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CUiGroup>(e)) {
		return false;
	}
	const auto& g = reg.get<ecs::CUiGroup>(e);
	if (g.panel != 0) {
		j["panel"] = entityIdString(static_cast<entt::entity>(g.panel));
	}
	if (g.parent != 0) {
		j["parent"] = entityIdString(static_cast<entt::entity>(g.parent));
	}
	j["order"] = g.order;
	if (g.orientation != ecs::CUiGroup::Orientation::Vertical) {
		j["orientation"] = ecs::uiOrientToken(g.orientation);
	}
	if (g.collapsed) {
		j["collapsed"] = true;
	}
	return true;
}

bool deserializeUiGroup(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CUiGroup g;
	if (j.contains("panel") && j["panel"].is_string()) {
		g.panel = static_cast<uint32_t>(entityIdFromString(j["panel"].get<std::string>()));
	}
	if (j.contains("parent") && j["parent"].is_string()) {
		g.parent = static_cast<uint32_t>(entityIdFromString(j["parent"].get<std::string>()));
	}
	g.order = j.value("order", g.order);
	g.orientation = readUiToken(j, "orientation", g.orientation, ecs::uiOrientFromToken);
	g.collapsed = j.value("collapsed", g.collapsed);
	reg.emplace_or_replace<ecs::CUiGroup>(e, std::move(g));
	return true;
}

bool serializeUiControl(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CUiControl>(e)) {
		return false;
	}
	const auto& c = reg.get<ecs::CUiControl>(e);
	j["panel"] = entityIdString(static_cast<entt::entity>(c.panel));
	if (c.group != 0) {
		j["group"] = entityIdString(static_cast<entt::entity>(c.group));
	}
	j["order"] = c.order;
	j["target"] = entityIdString(static_cast<entt::entity>(c.target));
	j["propertyKey"] = c.propertyKey;
	j["type"] = c.type;
	j["enabled"] = c.enabled;
	j["readOnly"] = c.readOnly;
	if (c.widget != ecs::CUiControl::Widget::Auto) {
		j["widget"] = ecs::uiWidgetToken(c.widget);
	}
	if (c.min != 0.f) {
		j["min"] = c.min;
	}
	if (c.max != 1.f) {
		j["max"] = c.max;
	}
	if (c.step != 0.01f) {
		j["step"] = c.step;
	}
	if (!c.options.empty()) {
		j["options"] = c.options;
	}
	return true;
}

bool deserializeUiControl(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CUiControl c;
	if (j.contains("panel") && j["panel"].is_string()) {
		c.panel = static_cast<uint32_t>(entityIdFromString(j["panel"].get<std::string>()));
	}
	if (j.contains("group") && j["group"].is_string()) {
		c.group = static_cast<uint32_t>(entityIdFromString(j["group"].get<std::string>()));
	}
	if (j.contains("target") && j["target"].is_string()) {
		c.target = static_cast<uint32_t>(entityIdFromString(j["target"].get<std::string>()));
	}
	c.order = j.value("order", c.order);
	c.propertyKey = j.value("propertyKey", c.propertyKey);
	c.type = j.value("type", c.type);
	c.enabled = j.value("enabled", c.enabled);
	c.readOnly = j.value("readOnly", c.readOnly);
	c.widget = readUiToken(j, "widget", c.widget, ecs::uiWidgetFromToken);
	c.min = j.value("min", c.min);
	c.max = j.value("max", c.max);
	c.step = j.value("step", c.step);
	if (j.contains("options") && j["options"].is_array()) {
		c.options = j["options"].get<std::vector<std::string>>();
	}
	reg.emplace_or_replace<ecs::CUiControl>(e, std::move(c));
	return true;
}

bool serializeUiAction(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CUiAction>(e)) {
		return false;
	}
	const auto& a = reg.get<ecs::CUiAction>(e);
	j["panel"] = entityIdString(static_cast<entt::entity>(a.panel));
	if (a.group != 0) {
		j["group"] = entityIdString(static_cast<entt::entity>(a.group));
	}
	j["order"] = a.order;
	j["actionId"] = a.actionId;
	j["enabled"] = a.enabled;
	return true;
}

bool deserializeUiAction(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CUiAction a;
	if (j.contains("panel") && j["panel"].is_string()) {
		a.panel = static_cast<uint32_t>(entityIdFromString(j["panel"].get<std::string>()));
	}
	if (j.contains("group") && j["group"].is_string()) {
		a.group = static_cast<uint32_t>(entityIdFromString(j["group"].get<std::string>()));
	}
	a.order = j.value("order", a.order);
	a.actionId = j.value("actionId", a.actionId);
	a.enabled = j.value("enabled", a.enabled);
	reg.emplace_or_replace<ecs::CUiAction>(e, std::move(a));
	return true;
}

void remapUiRefs(entt::registry& reg, const EntityIdMap& idMap) {
	auto remap = [&](uint32_t& id) {
		if (id == 0) {
			return;
		}
		const auto it = idMap.find(id);
		id = (it != idMap.end()) ? static_cast<uint32_t>(it->second) : 0;
	};
	for (auto e : reg.view<ecs::CUiGroup>()) {
		auto& g = reg.get<ecs::CUiGroup>(e);
		remap(g.panel);
		remap(g.parent);
	}
	for (auto e : reg.view<ecs::CUiControl>()) {
		auto& c = reg.get<ecs::CUiControl>(e);
		remap(c.panel);
		remap(c.group);
		remap(c.target);
	}
	for (auto e : reg.view<ecs::CUiAction>()) {
		auto& a = reg.get<ecs::CUiAction>(e);
		remap(a.panel);
		remap(a.group);
	}
}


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

void remapEntityField(entt::entity& e, const EntityIdMap& idMap) {
	if (e == entt::null) {
		return;
	}
	const auto it = idMap.find(static_cast<std::uint32_t>(e));
	e = (it != idMap.end()) ? it->second : entt::null;
}

void remapTextFont(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CText>()) {
		auto& t = reg.get<ecs::CText>(entity);
		remapEntityField(t.font, idMap);
	}
}

void remapTextPath(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CTextPath>()) {
		remapEntityField(reg.get<ecs::CTextPath>(entity).path, idMap);
	}
}

void remapFontFace(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CFontFace>()) {
		remapEntityField(reg.get<ecs::CFontFace>(entity).asset, idMap);
	}
}

void remapInstance(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CInstance>()) {
		remapEntityField(reg.get<ecs::CInstance>(entity).source, idMap);
	}
}

void remapPaintClip(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CPaintClip>()) {
		remapEntityField(reg.get<ecs::CPaintClip>(entity).path, idMap);
	}
}

void remapPaintMask(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CPaintMask>()) {
		remapEntityField(reg.get<ecs::CPaintMask>(entity).source, idMap);
	}
}

void remapPaintMarkers(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CPaintMarkers>()) {
		auto& m = reg.get<ecs::CPaintMarkers>(entity);
		remapEntityField(m.start, idMap);
		remapEntityField(m.mid, idMap);
		remapEntityField(m.end, idMap);
	}
}

void remapPaintFilter(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CPaintFilter>()) {
		remapEntityField(reg.get<ecs::CPaintFilter>(entity).filter, idMap);
	}
}

void remapPaintFilterStep(entt::registry& reg, const EntityIdMap& idMap) {
	for (auto entity : reg.view<ecs::CPaintFilterStep>()) {
		remapEntityField(reg.get<ecs::CPaintFilterStep>(entity).asset, idMap);
	}
}

bool serializeEntityRef(ordered_json& j, const char* key, entt::entity e) {
	if (e == entt::null) {
		return false;
	}
	j[key] = entityIdString(e);
	return true;
}

entt::entity readEntityRef(const ordered_json& j, const char* key) {
	if (!j.contains(key) || !j[key].is_string()) {
		return entt::null;
	}
	return entityIdFromString(j[key].get<std::string>());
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

bool serializePaintClip(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPaintClip>(e)) {
		return false;
	}
	return serializeEntityRef(j, "path", reg.get<ecs::CPaintClip>(e).path);
}

bool deserializePaintClip(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPaintClip c;
	c.path = readEntityRef(j, "path");
	reg.emplace_or_replace<ecs::CPaintClip>(e, c);
	return true;
}

bool serializePaintMask(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPaintMask>(e)) {
		return false;
	}
	const auto& m = reg.get<ecs::CPaintMask>(e);
	if (m.source == entt::null) {
		return false;
	}
	j["source"] = entityIdString(m.source);
	if (m.channel == ecs::CPaintMask::Channel::Alpha) {
		j["channel"] = "alpha";
	}
	return true;
}

bool deserializePaintMask(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPaintMask m;
	m.source = readEntityRef(j, "source");
	m.channel = j.value("channel", std::string("luminance")) == "alpha"
					? ecs::CPaintMask::Channel::Alpha
					: ecs::CPaintMask::Channel::Luminance;
	reg.emplace_or_replace<ecs::CPaintMask>(e, m);
	return true;
}

bool serializePaintMarkers(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPaintMarkers>(e)) {
		return false;
	}
	const auto& m = reg.get<ecs::CPaintMarkers>(e);
	bool any = false;
	any = serializeEntityRef(j, "start", m.start) || any;
	any = serializeEntityRef(j, "mid", m.mid) || any;
	any = serializeEntityRef(j, "end", m.end) || any;
	return any;
}

bool deserializePaintMarkers(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPaintMarkers m;
	m.start = readEntityRef(j, "start");
	m.mid = readEntityRef(j, "mid");
	m.end = readEntityRef(j, "end");
	reg.emplace_or_replace<ecs::CPaintMarkers>(e, m);
	return true;
}

bool serializePaintMarker(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPaintMarker>(e)) {
		return false;
	}
	const auto& m = reg.get<ecs::CPaintMarker>(e);
	j["width"] = m.width;
	j["height"] = m.height;
	if (m.ref.x != 0.f || m.ref.y != 0.f) {
		j["ref"] = vec2ToJson(m.ref);
	}
	if (m.orient == ecs::CPaintMarker::Orient::AutoStartReverse) {
		j["orient"] = "auto-start-reverse";
	} else if (m.orient == ecs::CPaintMarker::Orient::Angle) {
		j["orient"] = "angle";
		j["orientDegrees"] = m.orientDegrees;
	}
	if (m.units == ecs::CPaintMarker::Units::UserSpace) {
		j["units"] = "user-space";
	}
	return true;
}

bool deserializePaintMarker(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPaintMarker m;
	m.width = j.value("width", m.width);
	m.height = j.value("height", m.height);
	if (j.contains("ref")) {
		m.ref = vec2FromJson(j["ref"], m.ref);
	}
	const std::string o = j.value("orient", std::string("auto"));
	m.orient = o == "auto-start-reverse" ? ecs::CPaintMarker::Orient::AutoStartReverse
			   : o == "angle"			 ? ecs::CPaintMarker::Orient::Angle
										 : ecs::CPaintMarker::Orient::Auto;
	m.orientDegrees = j.value("orientDegrees", m.orientDegrees);
	m.units = j.value("units", std::string("stroke-width")) == "user-space"
				  ? ecs::CPaintMarker::Units::UserSpace
				  : ecs::CPaintMarker::Units::StrokeWidth;
	reg.emplace_or_replace<ecs::CPaintMarker>(e, m);
	return true;
}

bool serializePaintPattern(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPaintPattern>(e)) {
		return false;
	}
	const auto& p = reg.get<ecs::CPaintPattern>(e);
	j["width"] = p.width;
	j["height"] = p.height;
	if (p.units == ecs::CPaintPattern::Units::UserSpace) {
		j["units"] = "user-space";
	}
	if (p.contentUnits == ecs::CPaintPattern::Units::Object) {
		j["contentUnits"] = "object";
	}
	return true;
}

bool deserializePaintPattern(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPaintPattern p;
	p.width = j.value("width", p.width);
	p.height = j.value("height", p.height);
	p.units = j.value("units", std::string("object")) == "user-space"
				  ? ecs::CPaintPattern::Units::UserSpace
				  : ecs::CPaintPattern::Units::Object;
	p.contentUnits = j.value("contentUnits", std::string("user-space")) == "object"
						 ? ecs::CPaintPattern::Units::Object
						 : ecs::CPaintPattern::Units::UserSpace;
	reg.emplace_or_replace<ecs::CPaintPattern>(e, p);
	return true;
}

bool serializePaintOrder(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPaintOrder>(e)) {
		return false;
	}
	const auto& o = reg.get<ecs::CPaintOrder>(e);
	if (o.layers.empty()) {
		return false;
	}
	auto layers = ordered_json::array();
	for (auto layer : o.layers) {
		layers.push_back(layer == ecs::CPaintOrder::Layer::Stroke	 ? "stroke"
						 : layer == ecs::CPaintOrder::Layer::Markers ? "markers"
																	 : "fill");
	}
	j["layers"] = std::move(layers);
	return true;
}

bool deserializePaintOrder(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPaintOrder o;
	if (j.contains("layers") && j["layers"].is_array()) {
		for (const auto& layer : j["layers"]) {
			const std::string s = layer.get<std::string>();
			o.layers.push_back(s == "stroke"	? ecs::CPaintOrder::Layer::Stroke
							   : s == "markers" ? ecs::CPaintOrder::Layer::Markers
												: ecs::CPaintOrder::Layer::Fill);
		}
	}
	reg.emplace_or_replace<ecs::CPaintOrder>(e, std::move(o));
	return true;
}

bool serializePaintFilter(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPaintFilter>(e)) {
		return false;
	}
	const auto& f = reg.get<ecs::CPaintFilter>(e);
	bool any = serializeEntityRef(j, "filter", f.filter);
	if (f.primitiveUnits == ecs::CPaintFilter::Units::Object) {
		j["primitiveUnits"] = "object";
		any = true;
	}
	return any;
}

bool deserializePaintFilter(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPaintFilter f;
	f.filter = readEntityRef(j, "filter");
	f.primitiveUnits = j.value("primitiveUnits", std::string("user-space")) == "object"
						   ? ecs::CPaintFilter::Units::Object
						   : ecs::CPaintFilter::Units::UserSpace;
	reg.emplace_or_replace<ecs::CPaintFilter>(e, f);
	return true;
}

const char* filterKindName(ecs::CPaintFilterStep::Kind k) {
	switch (k) {
	case ecs::CPaintFilterStep::Kind::Blend:
		return "blend";
	case ecs::CPaintFilterStep::Kind::ColorMatrix:
		return "color-matrix";
	case ecs::CPaintFilterStep::Kind::ComponentTransfer:
		return "component-transfer";
	case ecs::CPaintFilterStep::Kind::Composite:
		return "composite";
	case ecs::CPaintFilterStep::Kind::Convolve:
		return "convolve";
	case ecs::CPaintFilterStep::Kind::DiffuseLight:
		return "diffuse-light";
	case ecs::CPaintFilterStep::Kind::Displacement:
		return "displacement";
	case ecs::CPaintFilterStep::Kind::DropShadow:
		return "drop-shadow";
	case ecs::CPaintFilterStep::Kind::Flood:
		return "flood";
	case ecs::CPaintFilterStep::Kind::Blur:
		return "blur";
	case ecs::CPaintFilterStep::Kind::Image:
		return "image";
	case ecs::CPaintFilterStep::Kind::Merge:
		return "merge";
	case ecs::CPaintFilterStep::Kind::Morphology:
		return "morphology";
	case ecs::CPaintFilterStep::Kind::Offset:
		return "offset";
	case ecs::CPaintFilterStep::Kind::SpecularLight:
		return "specular-light";
	case ecs::CPaintFilterStep::Kind::Tile:
		return "tile";
	case ecs::CPaintFilterStep::Kind::Turbulence:
		return "turbulence";
	}
	return "blur";
}

ecs::CPaintFilterStep::Kind filterKindFromName(const std::string& s) {
	if (s == "blend") {
		return ecs::CPaintFilterStep::Kind::Blend;
	}
	if (s == "color-matrix") {
		return ecs::CPaintFilterStep::Kind::ColorMatrix;
	}
	if (s == "component-transfer") {
		return ecs::CPaintFilterStep::Kind::ComponentTransfer;
	}
	if (s == "composite") {
		return ecs::CPaintFilterStep::Kind::Composite;
	}
	if (s == "convolve") {
		return ecs::CPaintFilterStep::Kind::Convolve;
	}
	if (s == "diffuse-light") {
		return ecs::CPaintFilterStep::Kind::DiffuseLight;
	}
	if (s == "displacement") {
		return ecs::CPaintFilterStep::Kind::Displacement;
	}
	if (s == "drop-shadow") {
		return ecs::CPaintFilterStep::Kind::DropShadow;
	}
	if (s == "flood") {
		return ecs::CPaintFilterStep::Kind::Flood;
	}
	if (s == "image") {
		return ecs::CPaintFilterStep::Kind::Image;
	}
	if (s == "merge") {
		return ecs::CPaintFilterStep::Kind::Merge;
	}
	if (s == "morphology") {
		return ecs::CPaintFilterStep::Kind::Morphology;
	}
	if (s == "offset") {
		return ecs::CPaintFilterStep::Kind::Offset;
	}
	if (s == "specular-light") {
		return ecs::CPaintFilterStep::Kind::SpecularLight;
	}
	if (s == "tile") {
		return ecs::CPaintFilterStep::Kind::Tile;
	}
	if (s == "turbulence") {
		return ecs::CPaintFilterStep::Kind::Turbulence;
	}
	return ecs::CPaintFilterStep::Kind::Blur;
}

bool serializePaintFilterStep(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPaintFilterStep>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CPaintFilterStep>(e);
	j["kind"] = filterKindName(s.kind);
	if (!s.in.empty()) {
		j["in"] = s.in;
	}
	if (!s.in2.empty()) {
		j["in2"] = s.in2;
	}
	if (s.stdDeviation != 0.f) {
		j["stdDeviation"] = s.stdDeviation;
	}
	if (s.offset.x != 0.f || s.offset.y != 0.f) {
		j["offset"] = vec2ToJson(s.offset);
	}
	if (!s.values.empty()) {
		j["values"] = s.values;
	}
	if (s.kind == ecs::CPaintFilterStep::Kind::Composite ||
		s.kind == ecs::CPaintFilterStep::Kind::Morphology) {
		const char* op = "over";
		switch (s.op) {
		case ecs::CPaintFilterStep::Operator::In:
			op = "in";
			break;
		case ecs::CPaintFilterStep::Operator::Out:
			op = "out";
			break;
		case ecs::CPaintFilterStep::Operator::Atop:
			op = "atop";
			break;
		case ecs::CPaintFilterStep::Operator::Xor:
			op = "xor";
			break;
		case ecs::CPaintFilterStep::Operator::Arithmetic:
			op = "arithmetic";
			break;
		case ecs::CPaintFilterStep::Operator::Erode:
			op = "erode";
			break;
		case ecs::CPaintFilterStep::Operator::Dilate:
			op = "dilate";
			break;
		default:
			break;
		}
		j["operator"] = op;
	}
	if (s.radius != 0.f) {
		j["radius"] = s.radius;
	}
	if (s.kind == ecs::CPaintFilterStep::Kind::Flood) {
		j["rgba"] = colorToJson(s.rgba);
	}
	serializeEntityRef(j, "asset", s.asset);
	return true;
}

bool deserializePaintFilterStep(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPaintFilterStep s;
	s.kind = filterKindFromName(j.value("kind", std::string("blur")));
	s.in = j.value("in", s.in);
	s.in2 = j.value("in2", s.in2);
	s.stdDeviation = j.value("stdDeviation", s.stdDeviation);
	if (j.contains("offset")) {
		s.offset = vec2FromJson(j["offset"], s.offset);
	}
	if (j.contains("values") && j["values"].is_array()) {
		s.values = j["values"].get<std::vector<float>>();
	}
	const std::string op = j.value("operator", std::string("over"));
	s.op = op == "in"			? ecs::CPaintFilterStep::Operator::In
		   : op == "out"		? ecs::CPaintFilterStep::Operator::Out
		   : op == "atop"		? ecs::CPaintFilterStep::Operator::Atop
		   : op == "xor"		? ecs::CPaintFilterStep::Operator::Xor
		   : op == "arithmetic" ? ecs::CPaintFilterStep::Operator::Arithmetic
		   : op == "erode"		? ecs::CPaintFilterStep::Operator::Erode
		   : op == "dilate"		? ecs::CPaintFilterStep::Operator::Dilate
								: ecs::CPaintFilterStep::Operator::Over;
	s.radius = j.value("radius", s.radius);
	if (j.contains("rgba")) {
		s.rgba = rgbaFromJson(j["rgba"], s.rgba);
	}
	s.asset = readEntityRef(j, "asset");
	reg.emplace_or_replace<ecs::CPaintFilterStep>(e, std::move(s));
	return true;
}

ordered_json gradientToJson(const ecs::CGradient& g) {
	ordered_json j;
	j["name"] = g.name;
	j["kind"] = g.kind == ecs::CGradient::Kind::Radial ? "radial" : "linear";
	j["interp"] = static_cast<int>(g.interp);
	j["spread"] = static_cast<int>(g.spread);
	j["angle"] = g.angle;
	j["center"] = vec2ToJson(g.center);
	j["innerRadius"] = g.innerRadius;
	j["outerRadius"] = g.outerRadius;
	ordered_json stops = ordered_json::array();
	for (const auto& s : g.stops) {
		stops.push_back({{"t", s.t}, {"rgba", vec4ToJson(s.rgba)}, {"intensity", s.intensity}});
	}
	j["stops"] = std::move(stops);
	return j;
}

ecs::CGradient gradientFromJson(const ordered_json& j) {
	ecs::CGradient g;
	g.name = j.value("name", g.name);
	if (j.contains("kind") && j["kind"].is_string()) {
		g.kind = j["kind"].get<std::string>() == "radial" ? ecs::CGradient::Kind::Radial
														  : ecs::CGradient::Kind::Linear;
	}
	g.interp = static_cast<ecs::CGradient::Interp>(j.value("interp", static_cast<int>(g.interp)));
	g.spread = static_cast<ecs::CGradient::Spread>(j.value("spread", static_cast<int>(g.spread)));
	g.angle = j.value("angle", g.angle);
	if (j.contains("center")) {
		g.center = vec2FromJson(j["center"], g.center);
	}
	g.innerRadius = j.value("innerRadius", g.innerRadius);
	g.outerRadius = j.value("outerRadius", g.outerRadius);
	if (j.contains("stops") && j["stops"].is_array()) {
		for (const auto& s : j["stops"]) {
			ecs::CGradientStop stop;
			stop.t = s.value("t", s.value("position", 0.f));
			if (s.contains("rgba")) {
				stop.rgba = vec4FromJson(s["rgba"]);
			} else if (s.contains("color")) {
				stop.rgba = vec4FromJson(s["color"]);
			}
			stop.intensity = s.value("intensity", 1.f);
			g.stops.push_back(stop);
		}
	}
	return g;
}

bool serializePaintLibrary(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPaintLibrary>(e)) {
		return false;
	}
	const auto& lib = reg.get<ecs::CPaintLibrary>(e);
	ordered_json grads = ordered_json::array();
	for (const auto& g : lib.gradients) {
		grads.push_back(gradientToJson(g));
	}
	j["gradients"] = std::move(grads);
	return true;
}

bool deserializePaintLibrary(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPaintLibrary lib;
	if (j.contains("gradients") && j["gradients"].is_array()) {
		for (const auto& g : j["gradients"]) {
			lib.gradients.push_back(gradientFromJson(g));
		}
	}
	reg.emplace_or_replace<ecs::CPaintLibrary>(e, std::move(lib));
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

/**
 * @brief `rig.spatial.frame` from `CSpatialFrame`.
 * @details Always writes every required field for the chosen `space` (`2d` or `3d`).
 */

} // namespace

namespace project {
namespace serializers_detail {

void registerUiTextPaintSerializers(ComponentSerializerRegistry& registry) {
	using project::addBoolMemberSerializer;
	using project::addMarkerSerializer;
	using project::addSerializer;
	using project::EntityIdMap;

	addSerializer<ecs::CUiPanel>(registry, "UiPanel", "rig.ui.panel", serializeUiPanel,
								 deserializeUiPanel);
	addSerializer<ecs::CUiGroup>(registry, "UiGroup", "rig.ui.group", serializeUiGroup,
								 deserializeUiGroup, remapUiRefs);
	addSerializer<ecs::CUiControl>(registry, "UiControl", "rig.ui.control", serializeUiControl,
								   deserializeUiControl);
	addSerializer<ecs::CUiAction>(registry, "UiAction", "rig.ui.action", serializeUiAction,
								  deserializeUiAction);
	addSerializer<ecs::CAssetRef>(registry, "AssetRef", "rig.media.asset_ref", serializeAssetRef,
								  deserializeAssetRef);
	addSerializer<ecs::CText>(
		registry, "Text", "rig.media.text", serializeText, deserializeText,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapTextFont(reg, idMap); });
	addSerializer<ecs::CTextPath>(
		registry, "TextPath", "rig.media.text_path", serializeTextPath, deserializeTextPath,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapTextPath(reg, idMap); });
	addSerializer<ecs::CFontFace>(
		registry, "FontFace", "rig.media.font_face", serializeFontFace, deserializeFontFace,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapFontFace(reg, idMap); });
	addSerializer<ecs::CInstance>(
		registry, "Instance", "rig.spatial.instance", serializeInstance, deserializeInstance,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapInstance(reg, idMap); });
	addSerializer<ecs::CPaintClip>(
		registry, "PaintClip", "rig.paint.clip", serializePaintClip, deserializePaintClip,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapPaintClip(reg, idMap); });
	addSerializer<ecs::CPaintMask>(
		registry, "PaintMask", "rig.paint.mask", serializePaintMask, deserializePaintMask,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapPaintMask(reg, idMap); });
	addSerializer<ecs::CPaintMarkers>(
		registry, "PaintMarkers", "rig.paint.markers", serializePaintMarkers,
		deserializePaintMarkers,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapPaintMarkers(reg, idMap); });
	addSerializer<ecs::CPaintMarker>(registry, "PaintMarker", "rig.paint.marker",
									 serializePaintMarker, deserializePaintMarker);
	addSerializer<ecs::CPaintPattern>(registry, "PaintPattern", "rig.paint.pattern",
									  serializePaintPattern, deserializePaintPattern);
	addSerializer<ecs::CPaintOrder>(registry, "PaintOrder", "rig.paint.order", serializePaintOrder,
									deserializePaintOrder);
	addSerializer<ecs::CPaintFilter>(
		registry, "PaintFilter", "rig.paint.filter", serializePaintFilter, deserializePaintFilter,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapPaintFilter(reg, idMap); });
	addSerializer<ecs::CPaintFilterStep>(
		registry, "PaintFilterStep", "rig.paint.filter_step", serializePaintFilterStep,
		deserializePaintFilterStep,
		[](entt::registry& reg, const EntityIdMap& idMap) { remapPaintFilterStep(reg, idMap); });
	addSerializer<ecs::CCurve>(registry, "Curve", "rig.anim.curve", serializeCurve,
							   deserializeCurve);
	addSerializer<ecs::CPaintLibrary>(registry, "PaintLibrary", "x.rigkit.paint_library",
									  serializePaintLibrary, deserializePaintLibrary);
}

} // namespace serializers_detail
} // namespace project
} // namespace rigkit
