#include "rigSystems.h"

#include "core/RigKitEngine.h"
#include "core/canvas/MCanvas.h"
#include "core/pack/MPack.h"
#include "core/pack/PackRegistry.h"
#include "ecs/MEcs.h"
#include "ecs/SystemRegistry.h"
#include "AnimSerializers.h"
#include "ComponentSerializers.h"
#include "SAnimClips.h"
#include "SCanvas.h"
#include "SHierarchy.h"
#include "SModulators.h"
#include "SOrbitDrive.h"
#include "SShapeRendering.h"
#include "STweens.h"
#include "rigProject.h"

#include <spdlog/spdlog.h>

namespace rigkit {

rigSystems::rigSystems() : IPack("rigSystems") {}

bool rigSystems::init() {
	spdlog::info("[rigSystems] init");
	return true;
}

void rigSystems::setup() {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	auto* ecs = engine->getECSManager();
	if (!ecs) {
		return;
	}

	ecs->registerSystem("SHierarchy", SystemPhase::Update, rigkit::ecs::SHierarchy);
	ecs->registerSystem("SCanvasUpdate", SystemPhase::Update, rigkit::ecs::SCanvasUpdate);
	ecs->registerSystem("SModulators", SystemPhase::Update, rigkit::ecs::SModulators);
	ecs->registerSystem("STweens", SystemPhase::Update, rigkit::ecs::STweens);
	ecs->registerSystem("SAnimClips", SystemPhase::Update, rigkit::ecs::SAnimClips);
	ecs->registerSystem("SOrbitDrive", SystemPhase::Update, rigkit::ecs::SOrbitDrive);

	// FBO / active Canvas present (no-op when no active canvas).
	ecs->registerSystem("SCanvasRender", SystemPhase::Draw, [engine](MEcs& e) {
		rigkit::ecs::SCanvasRender(e, engine->getCanvasManager());
	});

	ecs->registerSystem("SShapeRendering", SystemPhase::Draw, rigkit::ecs::SShapeRendering);

	if (auto* doc = getPack<rigProject>("rigProject")) {
		project::registerComponentSerializers(doc->serializer().registry());
		// Anim / mod codecs need the data pack's registerComponent catalog.
		// pack.json lists rigAnimComponent; still gate so a bare registerPack of
		// rigSystems alone does not file schemas for unregistered types.
		const bool haveAnim =
			engine->getPackManager() && engine->getPackManager()->getPack("rigAnimComponent");
		if (haveAnim) {
			anim::registerProjectSerializers(doc->serializer().registry());
			spdlog::info("[rigSystems] filed floor and anim .rig codecs");
		} else {
			spdlog::info("[rigSystems] filed floor .rig codecs (rigAnimComponent not loaded - "
						 "anim codecs skipped)");
		}
	} else {
		spdlog::warn("[rigSystems] rigProject not loaded - floor / anim .rig codecs skipped");
	}

	spdlog::info("[rigSystems] registered Update/Draw systems");
}

} // namespace rigkit

namespace {
struct rigSystemsRegistrar {
	rigSystemsRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigSystems", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigSystems>());
		});
	}
};
static rigSystemsRegistrar rigSystems_auto_reg;
} // namespace
