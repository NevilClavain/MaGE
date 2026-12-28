
/* -*-LIC_BEGIN-*- */
/*
*
* MaGE rendering framework
* Emmanuel Chaumont Copyright (c) 2013-2026
*
* This file is part of MaGE.
*
*    MaGE is free software: you can redistribute it and/or modify
*    it under the terms of the GNU General Public License as published by
*    the Free Software Foundation, either version 3 of the License, or
*    (at your option) any later version.
*
*    MaGE is distributed in the hope that it will be useful,
*    but WITHOUT ANY WARRANTY; without even the implied warranty of
*    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*    GNU General Public License for more details.
*
*    You should have received a copy of the GNU General Public License
*    along with MaGE.  If not, see <http://www.gnu.org/licenses/>.
*
*/
/* -*-LIC_END-*- */

#include "streamedopenenv.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <utility>
#include <list>

#include <chrono>

#include "aspects.h"

#include "d3d11system.h"
#include "timesystem.h"
#include "resourcesystem.h"
#include "worldsystem.h"
#include "dataprintsystem.h"
#include "renderingqueuesystem.h"
#include "streamersystem.h"

#include "resourcestatecontroler.h"

#include "sysengine.h"
#include "filesystem.h"
#include "logconf.h"

#include "logger_service.h"

#include "worldposition.h"
#include "animatorfunc.h"

#include "trianglemeshe.h"
#include "linemeshe.h"
#include "renderstate.h"

#include "animationbone.h"
#include "scenenode.h"


#include "syncvariable.h"
#include "animators_helpers.h"

#include "datacloud.h"

#include "shaders_service.h"
#include "textures_service.h"

#include "entitygraph_helpers.h"
#include "renderingpasses_helpers.h"
#include "shadows_helpers.h"

#include "maths_helpers.h"

using namespace mage;
using namespace mage::core;
using namespace mage::rendering;


void StreamedOpenEnv::init(const std::string p_appWindowsEntityName)
{
	Base::init(p_appWindowsEntityName);
	d3d11_system_events_openenv();
}


void StreamedOpenEnv::d3d11_system_events_openenv()
{
	const auto sysEngine{ SystemEngine::getInstance() };
	const auto d3d11System{ sysEngine->getSystem<mage::D3D11System>(d3d11SystemSlot) };

	const D3D11System::Callback d3d11_cb
	{
		[&, this](D3D11SystemEvent p_event, const std::string& p_id)
		{
			switch (p_event)
			{
				case D3D11SystemEvent::D3D11_WINDOW_READY:
				{
					auto& appwindowNode{ m_entitygraph.node(p_id) };
					const auto appwindow{ appwindowNode.data() };

					const auto& mainwindows_rendering_aspect{ appwindow->aspectAccess(mage::core::renderingAspect::id) };

					const float characteristics_v_width{ mainwindows_rendering_aspect.getComponent<float>("eg.std.viewportWidth")->getPurpose()};
					const float characteristics_v_height{ mainwindows_rendering_aspect.getComponent<float>("eg.std.viewportHeight")->getPurpose()};


					const auto dataCloud{ mage::rendering::Datacloud::getInstance() };

					const auto window_dims{ dataCloud->readDataValue<mage::core::maths::IntCoords2D>("mage.infos.window_resol") };

					const int w_width{ window_dims.x() };
					const int w_height{ window_dims.y() };


					m_perpective_projection.perspective(characteristics_v_width, characteristics_v_height, 1.0, 100000.00000000000);


					//////////////////////////////////////////


					//////////////////////////////////////////

					/////////// commons shaders params

					dataCloud->registerData<maths::Real4Vector>("mage.rendering.texture_keycolor_ps.key_color");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.rendering.texture_keycolor_ps.key_color", maths::Real4Vector(0, 0, 0, 1));


					dataCloud->registerData<maths::Real4Vector>("mage.scene.ambientlight.color");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.scene.ambientlight.color", maths::Real4Vector(0.21, 0.21, 0.21, 1));



					dataCloud->registerData<maths::Real4Vector>("mage.rendering.black_color");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.rendering.black_color", maths::Real4Vector(0.0, 0.0, 0.0, 1));

					dataCloud->registerData<maths::Real4Vector>("mage.rendering.white_color");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.rendering.white_color", maths::Real4Vector(1.0, 1.0, 1.0, 1));

					dataCloud->registerData<maths::Real4Vector>("mage.rendering.red_color");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.rendering.red_color", maths::Real4Vector(1.0, 0.0, 0.0, 1));



					dataCloud->registerData<maths::Real4Vector>("mage.scene.light0.dir");
					
					

					dataCloud->registerData<maths::Real4Vector>("mage.scene.fog.color");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.scene.fog.color", maths::Real4Vector(0.8, 0.9, 1, 1));

					dataCloud->registerData<maths::Real4Vector>("mage.scene.fog.density");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.scene.fog.density", maths::Real4Vector(0.003, 0, 0, 0));

					const auto skydomeOuterRadius{ dataCloud->readDataValue<double>("app.skydomeOuterRadius") };
					const auto skydomeInnerRadius{ dataCloud->readDataValue<double>("app.skydomeInnerRadius") };

					const auto skydomeSkyfromspace_ESun{ dataCloud->readDataValue<double>("app.skydomeSkyfromspace_ESun") };
					const auto skydomeSkyfromatmo_ESun{ dataCloud->readDataValue<double>("app.skydomeSkyfromatmo_ESun") };
					const auto skydomeGroundfromspace_ESun{ dataCloud->readDataValue<double>("app.skydomeGroundfromspace_ESun") };
					const auto skydomeGroundfromatmo_ESun{ dataCloud->readDataValue<double>("app.skydomeGroundfromatmo_ESun") };

					const auto skydomeWaveLength_x{ dataCloud->readDataValue<double>("app.skydomeWaveLength_x") };
					const auto skydomeWaveLength_y{ dataCloud->readDataValue<double>("app.skydomeWaveLength_y") };
					const auto skydomeWaveLength_z{ dataCloud->readDataValue<double>("app.skydomeWaveLength_z") };

					const auto skydomeKm{ dataCloud->readDataValue<double>("app.skydomeKm") };
					const auto skydomeKr{ dataCloud->readDataValue<double>("app.skydomeKr") };
					const auto skydomeScaleDepth{ dataCloud->readDataValue<double>("app.skydomeScaleDepth") };

					const auto groundLevel{ dataCloud->readDataValue<double>("app.groundLevel") };

					dataCloud->registerData<maths::Real4Vector>("mage.rendering.scene_skydome_ps.atmo_scattering_flag_0");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.rendering.scene_skydome_ps.atmo_scattering_flag_0", maths::Real4Vector(skydomeOuterRadius, skydomeInnerRadius, skydomeOuterRadius * skydomeOuterRadius, skydomeInnerRadius * skydomeInnerRadius));

					dataCloud->registerData<maths::Real4Vector>("mage.rendering.scene_skydome_ps.atmo_scattering_flag_1");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.rendering.scene_skydome_ps.atmo_scattering_flag_1", maths::Real4Vector(skydomeScaleDepth, 1.0 / skydomeScaleDepth, 1.0 / (skydomeOuterRadius - skydomeInnerRadius), (1.0 / (skydomeOuterRadius - skydomeInnerRadius)) / skydomeScaleDepth));

					dataCloud->registerData<maths::Real4Vector>("mage.rendering.scene_skydome_ps.atmo_scattering_flag_2");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.rendering.scene_skydome_ps.atmo_scattering_flag_2", maths::Real4Vector(1.0 / std::pow(skydomeWaveLength_x, 4.0), 1.0 / std::pow(skydomeWaveLength_y, 4.0), 1.0 / std::pow(skydomeWaveLength_z, 4.0), 0));

					dataCloud->registerData<maths::Real4Vector>("mage.rendering.scene_skydome_ps.atmo_scattering_flag_3");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.rendering.scene_skydome_ps.atmo_scattering_flag_3", maths::Real4Vector(skydomeKr, skydomeKm, 4.0 * skydomeKr * 3.1415927, 4.0 * skydomeKm * 3.1415927));

					dataCloud->registerData<maths::Real4Vector>("mage.rendering.scene_skydome_ps.atmo_scattering_flag_4");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.rendering.scene_skydome_ps.atmo_scattering_flag_4", maths::Real4Vector(skydomeSkyfromspace_ESun, skydomeSkyfromatmo_ESun, skydomeGroundfromspace_ESun, skydomeGroundfromatmo_ESun));

					dataCloud->registerData<maths::Real4Vector>("mage.rendering.scene_skydome_ps.atmo_scattering_flag_5");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.rendering.scene_skydome_ps.atmo_scattering_flag_5", maths::Real4Vector(0.0, 0.0, 0.0, 1));

					dataCloud->registerData<maths::Real4Vector>("mage.rendering.shadows_bias");
					dataCloud->updateDataValue<maths::Real4Vector>("mage.rendering.shadows_bias", maths::Real4Vector(0.075, 0, 0, 1.0));


					mage::core::FileContent<char> combiner_mod_2_RGB("./module_streamed_anims_config/combiner_mod_2_RGB.json");
					combiner_mod_2_RGB.load();
					
					mage::core::FileContent<char> combiner_cumul_2_RGB("./module_streamed_anims_config/combiner_cumul_2_RGB.json");
					combiner_cumul_2_RGB.load();

					mage::core::FileContent<char> combiner_cumul_3_RGB("./module_streamed_anims_config/combiner_cumul_3_RGB.json");
					combiner_cumul_3_RGB.load();

					mage::core::FileContent<char> combiner_for_fog("./module_streamed_anims_config/combiner_for_fog.json");
					combiner_for_fog.load();

					mage::core::FileContent<char> combiner_for_shadows("./module_streamed_anims_config/combiner_for_shadows.json");
					combiner_for_shadows.load();


					mage::core::FileContent<char> rendergraphFileContent("./module_streamed_anims_config/open_env_rendergraph.json");
					rendergraphFileContent.load();

					auto streamerSystemInstance{ dynamic_cast<mage::StreamerSystem*>(SystemEngine::getInstance()->getSystem(streamerSystemSlot)) };


					streamerSystemInstance->setAppWindowsEntityName(m_appWindowsEntityName);
					streamerSystemInstance->setRenderingQueueSystemSlot(Base::renderingQueueSystemSlot);
					streamerSystemInstance->setResourceSystemSlot(Base::resourceSystemSlot);
					streamerSystemInstance->setCharacteristicsViewSize(characteristics_v_width, characteristics_v_height);


					streamerSystemInstance->setViewgroupNameForShadowsRendering("openenv_main_graph");

					streamerSystemInstance->enableSystem(true);

					StreamerSystem::Configuration ss_config;
					ss_config.scene_size = 2400.0;
					ss_config.xtree_max_depth = 6;
					ss_config.max_neighbourood_depth = 3;
					ss_config.object_xtreenode_ratio = 0.04;
					

					// m_configuration.object_xtreenode_ratio the higher, the deepest in the tree the object will be stored (object will be stored in xtree node with dims close to object size)

					
					ss_config.xtree_type = StreamerSystem::XtreeType::QUADTREE;
					ss_config.center[0] = 0.0;
					ss_config.center[1] = skydomeInnerRadius;
					ss_config.center[0] = 0.0;

					streamerSystemInstance->configure(ss_config);

					streamerSystemInstance->parseCombiner(StreamerSystem::Combiners::COMBINER_MODULATE_2_RGB, combiner_mod_2_RGB.getData());
					streamerSystemInstance->parseCombiner(StreamerSystem::Combiners::COMBINER_CUMULATE_2_RGB, combiner_cumul_2_RGB.getData());
					streamerSystemInstance->parseCombiner(StreamerSystem::Combiners::COMBINER_CUMULATE_3_RGB, combiner_cumul_3_RGB.getData());
					streamerSystemInstance->parseCombiner(StreamerSystem::Combiners::COMBINER_FOG, combiner_for_fog.getData());
					streamerSystemInstance->parseCombiner(StreamerSystem::Combiners::COMBINER_SHADOWS, combiner_for_shadows.getData());

					const char viewgroup_json[] = R"json(
					{
						"name": "openenv_main_graph",
						"queue_entities":
						[
							"DiffuseChannelScene_Entity",
							"AmbientLitChannelScene_Entity",
							"EmissiveLitChannelScene_Entity",
							"DirectionalLitChannelScene_Entity",
							"ShadowsChannelScene_Entity",
							"ZdepthChannelScene_Entity"
						]
					}
					)json";

					streamerSystemInstance->buildViewgroup(viewgroup_json, Base::renderingQueueSystemSlot, Base::resourceSystemSlot);


					mage::RendergraphBlueprint bp;
					bp.lit_enabled = true;
					bp.fog_enabled = true;
					
					bp.shadows_enabled = true;

					bp.shadowsmap_config.view_direction_base_position = core::maths::Real3Vector(0.0, skydomeInnerRadius + groundLevel, 0.0);
					bp.shadowsmap_config.view_distance = 500.0;					
					bp.shadowsmap_config.output_resol = 8196;
					bp.shadowsmap_config.size = 1000.0;
					bp.shadowsmap_config.view_target_parent_level = 1;						
				
					streamerSystemInstance->buildRendergraphPart(bp, "screenRendering_Filter_DirectForward_Quad_Entity", w_width, w_height, characteristics_v_width, characteristics_v_height);

					///////HERE/////////


					// 2nd sphere entity
					{

						auto& entityNode{ m_entitygraph.add(m_entitygraph.node("app_Entity"), "sphere2_Entity") };
						const auto entity{ entityNode.data() };

						auto& tags_aspect{ entity->makeAspect(core::tagsAspect::id) };
						std::unordered_set<std::string> str_tags;
						str_tags.insert("#static");
						str_tags.insert("#frozen");						
						tags_aspect.addComponent<std::unordered_set<std::string>>("tags", str_tags);

						auto& streaming_aspect{ entity->makeAspect(core::streamingAspect::id) };
						streaming_aspect.addComponent<double>("meshe_size", 10.0);
						streaming_aspect.addComponent<std::string>("json_file", "sphere");
						streaming_aspect.addComponent<std::vector<std::string>>("rendergraph_parts", std::vector<std::string>
						{ 
							"DiffuseChannelScene_Entity",
							"AmbientLitChannelScene_Entity",
							"EmissiveLitChannelScene_Entity",
							"DirectionalLitChannelScene_Entity",
							"ZdepthChannelScene_Entity",
							"ShadowMapChannelScene_Entity",
							"ShadowsChannelScene_Entity"
						});

						
						auto& world_aspect{ entity->makeAspect(core::worldAspect::id) };
						world_aspect.addComponent<transform::Animator>("animator_positioning", transform::Animator
						(
							{},
							[=](const core::ComponentContainer& p_world_aspect,
								const core::ComponentContainer& p_time_aspect,
								const transform::WorldPosition&,
								const std::unordered_map<std::string, std::string>&)
							{

								maths::Matrix positionmat;
								positionmat.translation(-260.0, skydomeInnerRadius + groundLevel + 20.0, -40.0);

								transform::WorldPosition& wp{ p_world_aspect.getComponent<transform::WorldPosition>("position")->getPurpose() };
								wp.local_pos = wp.local_pos * positionmat;
							}
						));

						core::Entitygraph::Node& bufferRenderingQueueNode{ m_entitygraph.node("DiffuseChannelScene_Entity") };
						const auto bufferRenderingQueueEntity{ bufferRenderingQueueNode.data() };
						const auto& renderingAspect{ bufferRenderingQueueEntity->aspectAccess(core::renderingAspect::id) };

						const auto bufferRenderingQueue = &renderingAspect.getComponent<rendering::Queue>("renderingQueue")->getPurpose();



						world_aspect.addComponent<std::pair<mage::rendering::Queue*, core::maths::Real3Vector>>("projected_position", std::make_pair(bufferRenderingQueue, core::maths::Real3Vector(0.0, 0.0, 0.0)));
						world_aspect.addComponent<std::pair<mage::rendering::Queue*, double>>("distance_to_camera", std::make_pair(bufferRenderingQueue, 0));



						streamerSystemInstance->registerEntity(entity);

					}


					{

						RenderState rs_noculling(RenderState::Operation::SETCULLING, "none");
						RenderState rs_zbuffer(RenderState::Operation::ENABLEZBUFFER, "false");
						RenderState rs_fill(RenderState::Operation::SETFILLMODE, "solid");
						RenderState rs_texturepointsampling(RenderState::Operation::SETTEXTUREFILTERTYPE, "point");


						const std::vector<rendering::RenderState> collimator_sprite_rs_list = { rs_noculling, rs_zbuffer, rs_fill, rs_texturepointsampling };

						
						const auto sprite_collimator{ helpers::plug2DSpriteFromEntityProjectedPos(m_entitygraph, "screenRendering_Filter_DirectForward_Queue_Entity", "collimator_sprite", 
																									0.025, 0.025,
																									"sprite_vs", "sprite_ps", 
																									"target.bmp", 
																									collimator_sprite_rs_list, 
																									1000,
																									"sphere2_Entity")};


						helpers::plugTextFromEntityProjectedPos(m_entitygraph, "screenRendering_Filter_DirectForward_Queue_Entity", "collimator_text", { "sphere2", "CourierNew.10.spritefont", { 0, 200, 0, 255 } }, 
																	"sphere2_Entity", 0.0, 0.02);


						helpers::plugTextFromEntityProjectedPos(m_entitygraph, "screenRendering_Filter_DirectForward_Queue_Entity", "collimator_distance_text", { "xxx", "CourierNew.10.spritefont", { 0, 200, 0, 255 } },
																	"sphere2_Entity", 0.015, 0.0);

										
					}

					// lines quad
					{
						
						auto& entityNode{ m_entitygraph.add(m_entitygraph.node("app_Entity"), "wireframesquare_Entity") };
						const auto entity{ entityNode.data() };

						auto& tags_aspect{ entity->makeAspect(core::tagsAspect::id) };
						std::unordered_set<std::string> str_tags;
						str_tags.insert("#static");
						str_tags.insert("#frozen");
						tags_aspect.addComponent<std::unordered_set<std::string>>("tags", str_tags);

						auto& streaming_aspect{ entity->makeAspect(core::streamingAspect::id) };
						streaming_aspect.addComponent<double>("meshe_size", 10.0);
						streaming_aspect.addComponent<std::string>("json_file", "wireframe");
						streaming_aspect.addComponent<std::vector<std::string>>("rendergraph_parts", std::vector<std::string>
						{
							"DiffuseChannelScene_Entity",
							"AmbientLitChannelScene_Entity",
							"EmissiveLitChannelScene_Entity",
							"DirectionalLitChannelScene_Entity",
							"ZdepthChannelScene_Entity",
						});

						auto& resource_aspect{ entity->makeAspect(core::resourcesAspect::id) };
										
						TriangleMeshe square;
						square.push(Vertex(-3, -3, 0.0));
						square.push(Vertex(3, -3, 0.0));
						square.push(Vertex(3, 3, 0.0));
						square.push(Vertex(-3, 3, 0.0));

						TrianglePrimitive<unsigned int> t1{ 0, 1, 2 };
						TrianglePrimitive<unsigned int> t2{ 0, 2, 3 };

						square.push(t1);
						square.push(t2);

						square.computeResourceUID();
						square.setSourceID("TriangleMeshe");

						resource_aspect.addComponent<std::pair<std::pair<std::string, std::string>, TriangleMeshe>>("meshe", std::make_pair(std::make_pair("TriangleMeshe", "wireframesquare"), square));						


						ResourceStateControler::getInstance()->update(resource_aspect.getComponent<std::pair<std::pair<std::string, std::string>, TriangleMeshe>>("meshe")->getPurpose().second, TriangleMeshe::State::BLOBLOADED);
						

						auto& world_aspect{ entity->makeAspect(core::worldAspect::id) };
						world_aspect.addComponent<transform::Animator>("animator_positioning", transform::Animator
						(
							{},
							[=](const core::ComponentContainer& p_world_aspect,
								const core::ComponentContainer& p_time_aspect,
								const transform::WorldPosition&,
								const std::unordered_map<std::string, std::string>&)
							{

								maths::Matrix positionmat;
								positionmat.translation(-60.0, skydomeInnerRadius + groundLevel + 6.0, -40.0);

								transform::WorldPosition& wp{ p_world_aspect.getComponent<transform::WorldPosition>("position")->getPurpose() };
								wp.local_pos = wp.local_pos * positionmat;
							}
						));

						streamerSystemInstance->registerEntity(entity);
					}

					{
						auto& entityNode{ m_entitygraph.add(m_entitygraph.node("app_Entity"), "lines_wireframesquare_Entity") };
						const auto entity{ entityNode.data() };

						auto& tags_aspect{ entity->makeAspect(core::tagsAspect::id) };
						std::unordered_set<std::string> str_tags;
						str_tags.insert("#static");
						str_tags.insert("#frozen");
						tags_aspect.addComponent<std::unordered_set<std::string>>("tags", str_tags);

						auto& streaming_aspect{ entity->makeAspect(core::streamingAspect::id) };
						streaming_aspect.addComponent<double>("meshe_size", 10.0);
						streaming_aspect.addComponent<std::string>("json_file", "wireframe_lines");
						streaming_aspect.addComponent<std::vector<std::string>>("rendergraph_parts", std::vector<std::string>
						{
							"DiffuseChannelScene_Entity",
							"AmbientLitChannelScene_Entity",
							"EmissiveLitChannelScene_Entity",
							"DirectionalLitChannelScene_Entity",
							"ZdepthChannelScene_Entity",
						});

						auto& resource_aspect{ entity->makeAspect(core::resourcesAspect::id) };


						LineMeshe square;
						square.push(Vertex(-3, -3, 0.0));
						square.push(Vertex(3, -3, 0.0));
						square.push(Vertex(3, 3, 0.0));
						square.push(Vertex(-3, 3, 0.0));

						square.push({ 0, 1 });
						square.push({ 1, 2 });
						square.push({ 2, 3 });
						square.push({ 3, 0 });


						square.computeResourceUID();
						square.setSourceID("LineMeshe");

						resource_aspect.addComponent<std::pair<std::pair<std::string, std::string>, LineMeshe>>("lines_meshe", std::make_pair(std::make_pair("LineMeshe", "lines_wireframesquare"), square));
						
						ResourceStateControler::getInstance()->update(resource_aspect.getComponent<std::pair<std::pair<std::string, std::string>, LineMeshe>>("lines_meshe")->getPurpose().second, LineMeshe::State::BLOBLOADED);


						auto& world_aspect{ entity->makeAspect(core::worldAspect::id) };
						world_aspect.addComponent<transform::Animator>("animator_positioning", transform::Animator
						(
							{},
							[=](const core::ComponentContainer& p_world_aspect,
								const core::ComponentContainer& p_time_aspect,
								const transform::WorldPosition&,
								const std::unordered_map<std::string, std::string>&)
							{

								maths::Matrix positionmat;
								positionmat.translation(-75.0, skydomeInnerRadius + groundLevel + 6.0, -40.0);

								transform::WorldPosition& wp{ p_world_aspect.getComponent<transform::WorldPosition>("position")->getPurpose() };
								wp.local_pos = wp.local_pos * positionmat;
							}
						));

						streamerSystemInstance->registerEntity(entity);

					}

					////////////////////

					mage::core::FileContent<char> openEnvSceneFileContent("./module_streamed_anims_config/open_env_scene.json");
					openEnvSceneFileContent.load();

					streamerSystemInstance->buildScenegraphPart(openEnvSceneFileContent.getData(), "app_Entity", m_perpective_projection);


					auto renderingQueueSystemInstance{ dynamic_cast<mage::RenderingQueueSystem*>(SystemEngine::getInstance()->getSystem(Base::renderingQueueSystemSlot)) };
					renderingQueueSystemInstance->setViewGroupMainView("openenv_main_graph", "camera_Entity");
				}
				break;
			}
		}
	};

	d3d11System->registerSubscriber(d3d11_cb);
}

