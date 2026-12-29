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

#include <chrono>
#include <string>

#include <unordered_map>
#include <sstream>  
#include <utility>
#include <unordered_set>

#include <json_struct/json_struct.h>

#include "streamersystem.h"
#include "renderingqueuesystem.h"



#include "entity.h"
#include "entitygraph.h"
#include "aspects.h"
#include "ecshelpers.h"
#include "exceptions.h"
#include "texture.h"
#include "entitygraph_helpers.h"
#include "renderingpasses_helpers.h"
#include "animators_helpers.h"
#include "trianglemeshe.h"
#include "matrixchain.h"

#include "datacloud.h"

#include "filesystem.h"

using namespace mage;
using namespace mage::core;
using namespace mage::core::maths;


StreamerSystem::StreamerSystem(Entitygraph& p_entitygraph) : System(p_entitygraph),
m_localLogger("StreamerSystem", mage::core::logger::Configuration::getInstance())
{
    const auto dataCloud{ mage::rendering::Datacloud::getInstance() };
    dataCloud->registerData<std::string>("mage.timings.streamersystem");


    // Register callback for entitygraph events
    m_entitygraph.registerSubscriber([this](core::EntitygraphEvents p_event, const core::Entity& p_entity)
        {
            switch (p_event)
            {
                case core::EntitygraphEvents::ENTITYGRAPHNODE_ADDED:
                {
                    // push it to the queue to be processed later - in next run() call, because entity was just created so no any aspects added yet at this moment

                    m_newly_added_entities.push(const_cast<core::Entity*>(&p_entity));
                }
                break;

                case core::EntitygraphEvents::ENTITYGRAPHNODE_REMOVED:
                {
                    // TODO !!!
                }
                break;
            }
        });
}

void StreamerSystem::enableSystem(bool p_enabled)
{
    m_enabled = p_enabled;
}

bool StreamerSystem::isEnabled() const
{
    return m_enabled;
}

void StreamerSystem::setAppWindowsEntityName(const std::string& p_entityName)
{
    m_appWindowsEntityName = p_entityName;
}

void StreamerSystem::configure(const Configuration& p_config)
{
    if (!m_configured)
    {
        m_configuration = p_config;
        m_configured = true;
    }
}

void StreamerSystem::init_XTree(RendergraphPartData& p_rgpd)
{
    if (!m_configured)
    {
        _EXCEPTION("Not configured");
    }

    if (XtreeType::QUADTREE == m_configuration.xtree_type)
    {
        const SceneQuadTreeNode root_node{ m_configuration.scene_size, Real2Vector(0, 0),
                                            Real2Vector(-m_configuration.scene_size / 2, -m_configuration.scene_size / 2) + Real2Vector(m_configuration.center[0], m_configuration.center[2]),
                                            Real2Vector(m_configuration.scene_size / 2, m_configuration.scene_size / 2) + Real2Vector(m_configuration.center[0], m_configuration.center[2])};

        p_rgpd.quadtree_root = std::make_unique<core::QuadTreeNode<SceneQuadTreeNode>>(root_node);

        const std::function<void(QuadTreeNode<SceneQuadTreeNode>*, int)> expand
        {
            [&](QuadTreeNode<SceneQuadTreeNode>* p_current_node, int p_max_depth)
            {
                if (p_max_depth == p_current_node->getDepth())
                {
                    return;
                }

                p_current_node->split();

                const auto curr_node_pos{ p_current_node->getData().local_position };

                for (int i = 0; i < mage::core::QuadTreeNode<SceneQuadTreeNode>::ChildCount; i++)
                {
                    auto child { p_current_node->getChild(i) };

                    SceneQuadTreeNode childNodeContent;
                    childNodeContent.side_length = p_current_node->getData().side_length / 2;

                    switch (i)
                    {
                        case QuadTreeNode<SceneQuadTreeNode>::L0_UP_LEFT_INDEX:

                            childNodeContent.local_position[0] = curr_node_pos[0] - childNodeContent.side_length / 2;
                            childNodeContent.local_position[1] = curr_node_pos[1] - childNodeContent.side_length / 2;
                            break;

                        case QuadTreeNode<SceneQuadTreeNode>::L0_UP_RIGHT_INDEX:

                            childNodeContent.local_position[0] = curr_node_pos[0] + childNodeContent.side_length / 2;
                            childNodeContent.local_position[1] = curr_node_pos[1] - childNodeContent.side_length / 2;
                            break;

                        case QuadTreeNode<SceneQuadTreeNode>::L0_DOWN_RIGHT_INDEX:

                            childNodeContent.local_position[0] = curr_node_pos[0] + childNodeContent.side_length / 2;
                            childNodeContent.local_position[1] = curr_node_pos[1] + childNodeContent.side_length / 2;
                            break;

                        case QuadTreeNode<SceneQuadTreeNode>::L0_DOWN_LEFT_INDEX:

                            childNodeContent.local_position[0] = curr_node_pos[0] - childNodeContent.side_length / 2;
                            childNodeContent.local_position[1] = curr_node_pos[1] + childNodeContent.side_length / 2;
                            break;
                    }

                    childNodeContent.xz_min[0] = childNodeContent.local_position[0] - childNodeContent.side_length / 2 + m_configuration.center[0];
                    childNodeContent.xz_min[1] = childNodeContent.local_position[1] - childNodeContent.side_length / 2 + m_configuration.center[2];

                    childNodeContent.xz_max[0] = childNodeContent.local_position[0] + childNodeContent.side_length / 2 + m_configuration.center[0];
                    childNodeContent.xz_max[1] = childNodeContent.local_position[1] + childNodeContent.side_length / 2 + m_configuration.center[2];


                    child->setData(childNodeContent);

                    expand(child, p_max_depth);
                }
            }
        };

        expand(p_rgpd.quadtree_root.get(), m_configuration.xtree_max_depth);
    }
    else // XtreeType::OCTREE
    {
        const SceneOctreeNode root_node{ m_configuration.scene_size, Real3Vector(0, 0, 0),
                                            Real3Vector(-m_configuration.scene_size / 2, -m_configuration.scene_size / 2, -m_configuration.scene_size / 2) + Real3Vector(m_configuration.center[0], m_configuration.center[1], m_configuration.center[2]),
                                            Real3Vector(m_configuration.scene_size / 2, m_configuration.scene_size / 2, m_configuration.scene_size / 2) + Real3Vector(m_configuration.center[0], m_configuration.center[1], m_configuration.center[2]) };

        p_rgpd.octree_root = std::make_unique<core::OctreeNode<SceneOctreeNode>>(root_node);

        const std::function<void(OctreeNode<SceneOctreeNode>*, int)> expand
        {
            [&](OctreeNode<SceneOctreeNode>* p_current_node, int p_max_depth)
            {
                if (p_max_depth == p_current_node->getDepth())
                {
                    return;
                }

                p_current_node->split();

                const auto curr_node_pos{ p_current_node->getData().local_position };

                for (int i = 0; i < mage::core::OctreeNode<SceneOctreeNode>::ChildCount; i++)
                {
                    auto child { p_current_node->getChild(i) };

                    SceneOctreeNode childNodeContent;
                    childNodeContent.side_length = p_current_node->getData().side_length / 2;

                    switch (i)
                    {
                        case OctreeNode<SceneOctreeNode>::L0_UP_LEFT_INDEX:

                            childNodeContent.local_position[0] = curr_node_pos[0] - childNodeContent.side_length / 2;
                            childNodeContent.local_position[1] = curr_node_pos[1] - childNodeContent.side_length / 2;
                            childNodeContent.local_position[2] = curr_node_pos[2] - childNodeContent.side_length / 2;
                            break;

                        case OctreeNode<SceneOctreeNode>::L0_UP_RIGHT_INDEX:

                            childNodeContent.local_position[0] = curr_node_pos[0] + childNodeContent.side_length / 2;
                            childNodeContent.local_position[1] = curr_node_pos[1] - childNodeContent.side_length / 2;
                            childNodeContent.local_position[2] = curr_node_pos[2] - childNodeContent.side_length / 2;
                            break;

                        case OctreeNode<SceneOctreeNode>::L0_DOWN_RIGHT_INDEX:

                            childNodeContent.local_position[0] = curr_node_pos[0] + childNodeContent.side_length / 2;
                            childNodeContent.local_position[1] = curr_node_pos[1] - childNodeContent.side_length / 2;
                            childNodeContent.local_position[2] = curr_node_pos[2] + childNodeContent.side_length / 2;
                            break;

                        case OctreeNode<SceneOctreeNode>::L0_DOWN_LEFT_INDEX:

                            childNodeContent.local_position[0] = curr_node_pos[0] - childNodeContent.side_length / 2;
                            childNodeContent.local_position[1] = curr_node_pos[1] - childNodeContent.side_length / 2;
                            childNodeContent.local_position[2] = curr_node_pos[2] + childNodeContent.side_length / 2;
                            break;

                        case OctreeNode<SceneOctreeNode>::L1_UP_LEFT_INDEX:

                            childNodeContent.local_position[0] = curr_node_pos[0] - childNodeContent.side_length / 2;
                            childNodeContent.local_position[1] = curr_node_pos[1] + childNodeContent.side_length / 2;
                            childNodeContent.local_position[2] = curr_node_pos[2] - childNodeContent.side_length / 2;
                            break;

                        case OctreeNode<SceneOctreeNode>::L1_UP_RIGHT_INDEX:

                            childNodeContent.local_position[0] = curr_node_pos[0] + childNodeContent.side_length / 2;
                            childNodeContent.local_position[1] = curr_node_pos[1] + childNodeContent.side_length / 2;
                            childNodeContent.local_position[2] = curr_node_pos[2] - childNodeContent.side_length / 2;
                            break;

                        case OctreeNode<SceneOctreeNode>::L1_DOWN_RIGHT_INDEX:

                            childNodeContent.local_position[0] = curr_node_pos[0] + childNodeContent.side_length / 2;
                            childNodeContent.local_position[1] = curr_node_pos[1] + childNodeContent.side_length / 2;
                            childNodeContent.local_position[2] = curr_node_pos[2] + childNodeContent.side_length / 2;
                            break;

                        case OctreeNode<SceneOctreeNode>::L1_DOWN_LEFT_INDEX:

                            childNodeContent.local_position[0] = curr_node_pos[0] - childNodeContent.side_length / 2;
                            childNodeContent.local_position[1] = curr_node_pos[1] + childNodeContent.side_length / 2;
                            childNodeContent.local_position[2] = curr_node_pos[2] + childNodeContent.side_length / 2;
                            break;
                    }

                    childNodeContent.xyz_min[0] = childNodeContent.local_position[0] - childNodeContent.side_length / 2 + m_configuration.center[0];
                    childNodeContent.xyz_min[1] = childNodeContent.local_position[1] - childNodeContent.side_length / 2 + m_configuration.center[1];
                    childNodeContent.xyz_min[2] = childNodeContent.local_position[2] - childNodeContent.side_length / 2 + m_configuration.center[2];

                    childNodeContent.xyz_max[0] = childNodeContent.local_position[0] + childNodeContent.side_length / 2 + m_configuration.center[0];
                    childNodeContent.xyz_max[1] = childNodeContent.local_position[1] + childNodeContent.side_length / 2 + m_configuration.center[1];
                    childNodeContent.xyz_max[2] = childNodeContent.local_position[2] + childNodeContent.side_length / 2 + m_configuration.center[2];
                
                    child->setData(childNodeContent);

                    expand(child, p_max_depth);
                }
            }
        };

        expand(p_rgpd.octree_root.get(), m_configuration.xtree_max_depth);
    }
}

bool StreamerSystem::compute_entity(core::Entity* p_entity, const core::ComponentContainer& p_world_components)
{
    bool computed{ false };

    ///// compute matrix hierarchy

    const auto& entity_worldposition_list{ p_world_components.getComponentsByType<transform::WorldPosition>() };
    if (0 == entity_worldposition_list.size())
    {
        computed = true;
        return computed;
    }

    const auto& tagsAspect{ p_entity->aspectAccess(mage::core::tagsAspect::id) };
    const auto& entity_domains_list{ tagsAspect.getComponentsByType<mage::core::tagsAspect::GraphDomain>() };

    if (0 == entity_domains_list.size())
    {
        computed = true;
        return computed;

    }

    if (entity_domains_list.at(0)->getPurpose() != mage::core::tagsAspect::GraphDomain::SCENEGRAPH)
    {
        computed = true;
        return computed;
    }

    if (mage::helpers::checkTag(p_entity, "#alwaysRendered"))
    {
        // render it directly, and no need to add it in rgpd xtree_entities list
        if (!m_entity_renderings.at(p_entity->getId()).m_rendered)
        {
            m_entity_renderings.at(p_entity->getId()).m_request_rendering = true;
        }

        computed = true;
    }
    else
    {
        if (m_scene_entities_rg_parts.count(p_entity->getId()))
        {
            const std::unordered_set<std::string> scene_entity_rg_parts{ m_scene_entities_rg_parts.at(p_entity->getId()) };

            for (auto& rgpd : m_rendergraphpart_data)
            {
                for (const std::string& rendering_queue_id : rgpd.second.viewgroup.queue_entities)
                {
                    if (scene_entity_rg_parts.count(rendering_queue_id))
                    {
                        // can add this entity in this viewgroup/rgpd xtree
                        if (!rgpd.second.entities_to_monitor.count(p_entity->getId()))
                        {
                            XTreeEntity xtreeEnt;
                            xtreeEnt.entity = p_entity;

                            const bool frozen_tag{ mage::helpers::checkTag(p_entity, "#frozen") };
                            const bool static_tag{ mage::helpers::checkTag(p_entity, "#static") };

                            if (static_tag || frozen_tag)
                            {
                                xtreeEnt.static_object = true;
                            }

                            rgpd.second.entities_to_monitor[p_entity->getId()] = xtreeEnt;
                            computed = true;
                        }
                    }
                }
            }
        }
    }

    return computed;
}

void StreamerSystem::run()
{
    const auto dataCloud{ mage::rendering::Datacloud::getInstance() };

    const auto start_time{ std::chrono::high_resolution_clock::now() };

    if (!m_enabled)
    {
        return;
    }

    while (!m_newly_added_entities.empty())
    {
        core::Entity* newly_added_entity{ m_newly_added_entities.front() };
        
        if (newly_added_entity->hasAspect(core::worldAspect::id))
        {
            const auto& world_aspect{ newly_added_entity->aspectAccess(worldAspect::id) };

            bool computed = compute_entity(newly_added_entity, world_aspect);
            if (computed)
            {
                m_newly_added_entities.pop();
            }
        }
        else
        {
            m_newly_added_entities.pop();
        }        
    }
    
    /////////////////////////////////////////////////////////
    // XTrees updating
    // 
    for (auto& rgpd : m_rendergraphpart_data)
    {
        auto& rgpd_data = rgpd.second;

        if (XtreeType::QUADTREE == m_configuration.xtree_type)
        {
            const std::function<bool(const StreamerSystem::XTreeEntity&)> has_node
            {
                [&](const StreamerSystem::XTreeEntity& p_xe) -> bool
                {
                    return (p_xe.quadtree_node != nullptr);
                } 
            };

            /////////////////////////////////////////////////////////////////////////////////

            const std::function<bool(StreamerSystem::XTreeEntity&, const core::maths::Matrix&)> is_inside
            {
                [&](StreamerSystem::XTreeEntity& p_xe, const core::maths::Matrix& p_global_pos) -> bool
                {
                    return is_inside_quadtreenode(p_xe.quadtree_node->getData(), p_global_pos);
                }
            };

            update_XTree<SceneQuadTreeNode, core::QuadTreeNode<SceneQuadTreeNode>>(rgpd_data.quadtree_root.get(), rgpd_data.entities_to_monitor, m_place_cam_on_quadtree_leaf, m_place_obj_on_quadtree_leaf, has_node, is_inside);
        }
        else // XtreeType::OCTREE
        {
            const std::function<bool(const StreamerSystem::XTreeEntity&)> has_node
            {
                [&](const StreamerSystem::XTreeEntity& p_xe) -> bool
                {
                    return (p_xe.octree_node != nullptr);
                }
            };

            /////////////////////////////////////////////////////////////////////////////////

            const std::function<bool(StreamerSystem::XTreeEntity&, const core::maths::Matrix&)> is_inside
            {
                [&](StreamerSystem::XTreeEntity& p_xe, const core::maths::Matrix& p_global_pos) -> bool
                {
                    return is_inside_octreenode(p_xe.octree_node->getData(), p_global_pos);
                }
            };


            update_XTree<SceneOctreeNode, core::OctreeNode<SceneOctreeNode>>(rgpd_data.octree_root.get(), rgpd_data.entities_to_monitor, m_place_cam_on_octree_leaf, m_place_obj_on_octree_leaf, has_node, is_inside);
        }
    }

    if (m_xtree_check_enabled)
    {
        auto renderingQueueSystemInstance{ dynamic_cast<mage::RenderingQueueSystem*>(SystemEngine::getInstance()->getSystem(m_renderingQueueSystemSlot)) };

        /////////////////////////////////////////////////////////
        // XTree check
        //
        for (auto& rgpd : m_rendergraphpart_data)
        {
            RendergraphPartData& rgpd_data = rgpd.second;

            if (XtreeType::QUADTREE == m_configuration.xtree_type)
            {
                const std::function<core::QuadTreeNode<SceneQuadTreeNode>* (const XTreeEntity&)> get_quadtree_node_func
                {
                    [](const XTreeEntity& p_xe) -> core::QuadTreeNode<SceneQuadTreeNode>*
                    {
                        return p_xe.quadtree_node;
                    }
                };

                check_XTree<SceneQuadTreeNode, core::QuadTreeNode<SceneQuadTreeNode>>(rgpd.first, rgpd_data.entities_to_monitor, rgpd_data.viewgroup, get_quadtree_node_func);

				//////////////////////////////////////////////////////////////////////////////
				////// feed current quadtree leaves for this viewgroup

                const auto current_views{ renderingQueueSystemInstance->getViewGroupCurrentViews(rgpd_data.viewgroup.name) };
                const std::string main_camera_id{ current_views.first };

                if (main_camera_id != "" && rgpd_data.entities_to_monitor.count(main_camera_id))
                {
                    XTreeEntity camera_xe{ rgpd_data.entities_to_monitor.at(main_camera_id) };

                    core::QuadTreeNode<SceneQuadTreeNode>* node_containing_camera{ camera_xe.quadtree_node };
					m_current_quadtree_leaves[rgpd.first] = node_containing_camera;
                }

                //////////////////////////////////////////////////////////////////////////////

                if (m_shadows_rendered)
                {
                    auto& lookat_world_aspect{ m_shadowmap_lookatJoint_Entity->aspectAccess(core::worldAspect::id) };
 
                    if (m_current_quadtree_leaves.count(m_viewgroup_name_for_shadows_rendering))
                    {
                        core::QuadTreeNode<SceneQuadTreeNode>* quadtree_leaf{ m_current_quadtree_leaves.at(m_viewgroup_name_for_shadows_rendering) };

                        for(int i = 0; i < m_view_target_parent_level; i++)
                        {
                            core::QuadTreeNode<SceneQuadTreeNode>* parent = quadtree_leaf->getParent();
                            if(parent != nullptr)
                            {
                                quadtree_leaf = parent;
							}
						}

                        // update shadowmap lookat_localpos
                        core::maths::Real3Vector& lookat_targetpos{ lookat_world_aspect.getComponent<core::maths::Real3Vector>("lookat_targetpos")->getPurpose() };                        
                        lookat_targetpos[0] = quadtree_leaf->getData().local_position[0];
                        lookat_targetpos[1] = m_view_direction_base_position[1];
                        lookat_targetpos[2] = quadtree_leaf->getData().local_position[1];


                        // update shadowmap lookat_localpos
                        auto& lookat_world_aspect{ m_shadowmap_lookatJoint_Entity->aspectAccess(core::worldAspect::id) };
                        core::maths::Real3Vector& lookat_localpos{ lookat_world_aspect.getComponent<core::maths::Real3Vector>("lookat_localpos")->getPurpose() };

                        auto light_locale{ m_light_vector };
                        light_locale.normalize();
                        light_locale.scale(m_view_distance);
                        light_locale.negate();

						core::maths::Real3Vector new_lookat_localpos{ lookat_targetpos[0] + light_locale[0], 
                                                                        lookat_targetpos[1] + light_locale[1],
                                                                        lookat_targetpos[2] + light_locale[2] };

						lookat_localpos = new_lookat_localpos;
                    }
                }

            }
            else // XtreeType::OCTREE
            {
                const std::function<core::OctreeNode<SceneOctreeNode>* (const XTreeEntity&)> get_octree_node_func
                {
                    [](const XTreeEntity& p_xe) -> core::OctreeNode<SceneOctreeNode>*
                    {
                        return p_xe.octree_node;
                    }
                };

                check_XTree<SceneOctreeNode, core::OctreeNode<SceneOctreeNode>>(rgpd.first, rgpd_data.entities_to_monitor, rgpd_data.viewgroup, get_octree_node_func);

                //////////////////////////////////////////////////////////////////////////////
                ////// feed current octree leaves for this viewgroup

                const auto current_views{ renderingQueueSystemInstance->getViewGroupCurrentViews(rgpd_data.viewgroup.name) };
                const std::string main_camera_id{ current_views.first };

                if (main_camera_id != "" && rgpd_data.entities_to_monitor.count(main_camera_id))
                {
                    XTreeEntity camera_xe{ rgpd_data.entities_to_monitor.at(main_camera_id) };

                    core::OctreeNode<SceneOctreeNode>* node_containing_camera{ camera_xe.octree_node };
                    m_current_octree_leaves[rgpd.first] = node_containing_camera;
                }

                //////////////////////////////////////////////////////////////////////////////

                if (m_shadows_rendered)
                {
                    auto& lookat_world_aspect{ m_shadowmap_lookatJoint_Entity->aspectAccess(core::worldAspect::id) };

                    if (m_current_octree_leaves.count(m_viewgroup_name_for_shadows_rendering))
                    {
                        core::OctreeNode<SceneOctreeNode>* octree_leaf{ m_current_octree_leaves.at(m_viewgroup_name_for_shadows_rendering) };

                        for (int i = 0; i < m_view_target_parent_level; i++)
                        {
                            core::OctreeNode<SceneOctreeNode>* parent = octree_leaf->getParent();
                            if (parent != nullptr)
                            {
                                octree_leaf = parent;
                            }

                        }
                        
                        core::maths::Real3Vector& lookat_targetpos{ lookat_world_aspect.getComponent<core::maths::Real3Vector>("lookat_targetpos")->getPurpose() };
                        lookat_targetpos[0] = octree_leaf->getData().local_position[0];
                        lookat_targetpos[1] = octree_leaf->getData().local_position[1];
                        lookat_targetpos[2] = octree_leaf->getData().local_position[2];     

                        // update shadowmap lookat_localpos
                        auto& lookat_world_aspect{ m_shadowmap_lookatJoint_Entity->aspectAccess(core::worldAspect::id) };
                        core::maths::Real3Vector& lookat_localpos{ lookat_world_aspect.getComponent<core::maths::Real3Vector>("lookat_localpos")->getPurpose() };

                        auto light_locale{ m_light_vector };
                        light_locale.normalize();
                        light_locale.scale(m_view_distance);
                        light_locale.negate();

                        core::maths::Real3Vector new_lookat_localpos{ lookat_targetpos[0] + light_locale[0],
                                                                        lookat_targetpos[1] + light_locale[1],
                                                                        lookat_targetpos[2] + light_locale[2] };

                        lookat_localpos = new_lookat_localpos;

                    }
                }
            }
        }
    }

    
    /////////////////////////////////////////////////////////
    // loop on entity rendering entries
    /////////////////////////////////////////////////////////


    //VVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVV
    //VVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVV
    //VVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVV
    for (auto& e : m_entity_renderings)
    {
		bool one_treated{ false };

        if (0 == e.second.m_rendering_state_current_ttl)
        {
            if (e.second.m_request_rendering && !e.second.m_rendered)
            {
                register_to_queues(e.second.m_channels, m_scene_entities.at(e.first));
                e.second.m_rendered = true;

                one_treated = true;
                e.second.m_rendering_state_current_ttl = EntityRendering::m_rendering_state_ttl_max;
            }
            else if (!e.second.m_request_rendering && e.second.m_rendered)
            {
				Entity* entity_ptr{ m_scene_entities.at(e.first) };

				bool can_remove{ true };

                if(entity_ptr->hasAspect(mage::core::resourcesAspect::id))
                {
					const auto& resource_components{ entity_ptr->aspectAccess(mage::core::resourcesAspect::id) };

                    const auto shaders_list{ resource_components.getComponentsByType<std::pair<std::string, Shader>>() };
                    for (auto& e : shaders_list)
                    {
                        auto& shader{ e->getPurpose().second };
                        const auto filename{ e->getPurpose().first };

                        const auto state{ shader.getState() };
                        if (Shader::State::BLOBLOADING == state || Shader::State::BLOBLOADED == state || Shader::State::RENDERERLOADING == state)
                        {
                            can_remove = false;
                        }
                    }

                    const auto textures_list{ resource_components.getComponentsByType<std::pair<size_t, std::pair<std::string, Texture>>>() };
                    for (auto& e : textures_list)
                    {
                        auto& staged_texture{ e->getPurpose() };
                        Texture& texture{ staged_texture.second.second };
                        const auto filename{ staged_texture.second.first };

                        const auto state{ texture.getState() };
                        if (Texture::State::BLOBLOADING == state || Texture::State::BLOBLOADED == state || Texture::State::RENDERERLOADING == state)
                        {
                            can_remove = false;
                        }
                    }
				}

                if (can_remove)
                {
                    unregister_from_queues(entity_ptr);
                    e.second.m_rendered = false;

                    one_treated = true;
                    e.second.m_rendering_state_current_ttl = EntityRendering::m_rendering_state_ttl_max;
                }
            }
        }

		e.second.m_rendering_state_current_ttl--;
        if (e.second.m_rendering_state_current_ttl < 0)
        {
            e.second.m_rendering_state_current_ttl = 0;
        }

        if (one_treated)
        {
            break;
        }
    }

    //VVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVV
    //VVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVV
    //VVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVVV
    
    const auto end_time{ std::chrono::high_resolution_clock::now() };
    const auto duration{ std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time) };
    
    dataCloud->updateDataValue<std::string>("mage.timings.streamersystem", std::to_string(duration.count()) + " ms");
}


void StreamerSystem::buildScenegraphPart(const std::string& p_jsonsource, const std::string& p_parentEntityId, const mage::core::maths::Matrix p_perspective_projection)
{
    json::Scenegraph sg;

    JS::ParseContext parseContext(p_jsonsource);
    if (parseContext.parseTo(sg) != JS::Error::NoError)
    {
        const auto errorStr{ parseContext.makeErrorString() };
        _EXCEPTION("Cannot parse scenegraph: " + errorStr);
    }
   
    for (const auto& e : sg.entities)
    {
        mage::core::FileContent<char> entityFileContent("./module_streamed_anims_config/" + e.file + ".json");
        entityFileContent.load();

        std::unordered_map<std::string, std::string> file_string_args;
        for (const json::FileStringArgument& file_string_arg : e.file_string_args)
        {
            file_string_args.emplace(file_string_arg.key, file_string_arg.value);
        }

        std::unordered_map<std::string, std::unique_ptr<IValueGenerator>> generators;
                       
        int index{ 0 };
        for (const auto& instance_animator : e.instances_factory.animators)        
        {            
            auto file_string_args_1 = file_string_args;
            if (index > 0)
            {
                const auto ext{ std::to_string(index) };
                // extend entity id with index number
                for (auto& file_str_arg : file_string_args_1)
                {
                    file_str_arg.second += "_clone_" + ext;
                }
            }

            build_scenegraph_entity(entityFileContent.getData(), e.rendergraph_parts, instance_animator, e.tags, e.meshe_size, p_parentEntityId, p_perspective_projection, file_string_args_1, e.file_realvector3_args, generators);
            index++;
        }

        for (const auto& instance_animator_repeat : e.instances_factory.animator_repeat)
        {              
            const auto instance_animator{ instance_animator_repeat.animator };
            
            init_values_generator_from_matrix_factory(instance_animator.matrix_factory_chain, generators);

            for (int i = 0; i < instance_animator_repeat.number; i++)
            {
                auto file_string_args_2 = file_string_args;
                if (index > 0)
                {
                    const auto ext{ std::to_string(index) };
                    // extend entity id with index number
                    for (auto& file_str_arg : file_string_args_2)
                    {
                        file_str_arg.second += "_clone_" + ext;
                    }
                }

                const auto instance_animator{ instance_animator_repeat.animator };

                build_scenegraph_entity(entityFileContent.getData(), e.rendergraph_parts, instance_animator, e.tags, e.meshe_size, p_parentEntityId, p_perspective_projection, file_string_args_2, e.file_realvector3_args, generators);
                index++;
            }
        }

    }
}

void StreamerSystem::build_scenegraph_entity(const std::string& p_jsonsource, const std::vector<std::string>& p_rendergraph_parts,
                                                                                    const json::Animator& p_animator, 
                                                                                    const std::vector<std::string>& p_tags, 
                                                                                    double p_meshe_size,
                                                                                    const std::string& p_parentEntityId, 
                                                                                    const mage::core::maths::Matrix p_perspective_projection,
                                                                                    const std::unordered_map<std::string, std::string> p_file_args,
                                                                                    const std::vector<json::Real3Vector>& p_file_realvector3_args,
                                                                                    const std::unordered_map<std::string, std::unique_ptr<IValueGenerator>>& p_generators)
{
    json::ScenegraphEntitiesCollection sgc;

    JS::ParseContext parseContext(p_jsonsource);
    if (parseContext.parseTo(sgc) != JS::Error::NoError)
    {
        const auto errorStr{ parseContext.makeErrorString() };
        _EXCEPTION("Cannot parse scenegraph entity: " + errorStr);
    }

    const std::function<void(const json::ScenegraphEntity&, const std::string&, const json::Animator&)> browseHierarchy
    {
        [&](const json::ScenegraphEntity& p_node, const std::string& p_parent_id, const json::Animator& p_animator)
        {
            const std::string entity_id { filter_arguments_stack(p_node.id, p_file_args) };

			m_objects_sizes[entity_id] = p_meshe_size;
            
            for (size_t i = 0; i < p_rendergraph_parts.size(); i++)
            {
                m_scene_entities_rg_parts[entity_id].insert(p_rendergraph_parts[i]);
            }

            if ("" != p_node.helper)
            {
                if ("plugCamera" == p_node.helper)
                {
                    core::Entity* camera_entity{ helpers::plugCamera(m_entitygraph, p_perspective_projection, p_parent_id, entity_id) };
                    register_scene_entity(camera_entity);
                }
            }
            else
            {
                auto& entityNode{ m_entitygraph.add(m_entitygraph.node(p_parent_id), entity_id) };
                const auto entity{ entityNode.data() };

                // create base aspects
                auto& time_aspect{ entity->makeAspect(core::timeAspect::id) };
                auto& world_aspect{ entity->makeAspect(core::worldAspect::id) };
                auto& resource_aspect{ entity->makeAspect(core::resourcesAspect::id) };
                auto& tags_aspect{ entity->makeAspect(core::tagsAspect::id) };

                // tags
                ///////////////////////////////////////////////
                
                tags_aspect.addComponent<core::tagsAspect::GraphDomain>("domain", core::tagsAspect::GraphDomain::SCENEGRAPH);

                std::unordered_set<std::string> str_tags;
                for (const auto& tag : p_tags)
                {
                    str_tags.insert(tag);                    
                }
                tags_aspect.addComponent<std::unordered_set<std::string>>("string_tags", str_tags);

                // World Aspect

                if ("gimbalLockJoin" == p_animator.helper)
                {
                    world_aspect.addComponent<transform::WorldPosition>("position");

                    world_aspect.addComponent<double>("gbl_theta", 0);
                    world_aspect.addComponent<double>("gbl_phi", 0);
                    world_aspect.addComponent<double>("gbl_speed", 0);

                    core::maths::Matrix positionmat;
                    world_aspect.addComponent<core::maths::Real3Vector>("gbl_pos", maths::Real3Vector(0.0, 0.0, 0.0));

                    world_aspect.addComponent<transform::Animator>("animator", transform::Animator(
                        {
                            // input-output/components keys id mapping
                            {"gimbalLockJointAnim.theta", "gbl_theta"},
                            {"gimbalLockJointAnim.phi", "gbl_phi"},
                            {"gimbalLockJointAnim.pos", "gbl_pos"},
                            {"gimbalLockJointAnim.speed", "gbl_speed"},
                            {"gimbalLockJointAnim.output", "position"}

                        }, helpers::makeGimbalLockJointAnimator())
                    );
                }

                else if ("lookatJoin" == p_animator.helper)
                {
                    world_aspect.addComponent<transform::WorldPosition>("lookat_output");
                    world_aspect.addComponent<core::maths::Real3Vector>("lookat_localpos", core::maths::Real3Vector(0.0, 0.0, 0.0));


                    world_aspect.addComponent<std::function<core::maths::Real3Vector(const std::string&)>>("lookat_gettargetpos",
                        [this](const std::string& p_entityid) -> core::maths::Real3Vector
                        {
                            if (!m_entitygraph.hasNode(p_entityid))
                            {
                                return core::maths::Real3Vector(0, 0, 0);
                            }

                            auto& targetNode{ m_entitygraph.node(p_entityid) };
                            const auto targetEntity{ targetNode.data() };

                            const auto& worldAspect{ targetEntity->aspectAccess(core::worldAspect::id) };
                            const auto& entity_worldposition_list{ worldAspect.getComponentsByType<transform::WorldPosition>() };

                            const transform::WorldPosition& entity_worldposition{ entity_worldposition_list.at(0)->getPurpose() };

							const auto global_pos{ *entity_worldposition.global_pos };

                            core::maths::Real3Vector pos(global_pos(3, 0),
                                global_pos(3, 1),
                                global_pos(3, 2));
                            return pos;
                        }
                    );

                    const std::string target_entity_id{ filter_arguments_stack(p_animator.helper_strings_args.at(0), p_file_args) };

                    world_aspect.addComponent<transform::Animator>("animator", transform::Animator(
                        {
                            {"lookatJointAnim.output", "lookat_output"},
                            {"lookatJointAnim.localpos", "lookat_localpos"},
                            {"lookatJointAnim.target", target_entity_id},
                            {"lookatJointAnim.gettargetpos", "lookat_gettargetpos"},

                        }, helpers::makeLookatEntityJointAnimator())
                    );
                }

                else if ("sliderJoin" == p_animator.helper)
                {
                    world_aspect.addComponent<transform::WorldPosition>("slider_output");

                    double speed_x;
                    double speed_y;
                    double speed_z;

                    // if vector3 arg provided to file
                    if (p_file_realvector3_args.size())
                    {
                        speed_x = p_file_realvector3_args.at(0).x;
                        speed_y = p_file_realvector3_args.at(0).y;
                        speed_z = p_file_realvector3_args.at(0).z;
                    }
                    else
                    {
                        speed_x = p_animator.helper_realvector3_args.at(0).x;
                        speed_y = p_animator.helper_realvector3_args.at(0).y;
                        speed_z = p_animator.helper_realvector3_args.at(0).z;
                    }

                    SyncVariable x_slide_pos(SyncVariable::Type::POSITION, speed_x, SyncVariable::Direction::INC, 0.0);
                    x_slide_pos.state = SyncVariable::State::OFF;

                    SyncVariable y_slide_pos(SyncVariable::Type::POSITION, speed_y, SyncVariable::Direction::INC, 0.0);
                    y_slide_pos.state = SyncVariable::State::OFF;

                    SyncVariable z_slide_pos(SyncVariable::Type::POSITION, speed_z, SyncVariable::Direction::INC, 0.0);
                    z_slide_pos.state = SyncVariable::State::OFF;

                    time_aspect.addComponent<SyncVariable>("x_slide_pos", x_slide_pos);
                    time_aspect.addComponent<SyncVariable>("y_slide_pos", y_slide_pos);
                    time_aspect.addComponent<SyncVariable>("z_slide_pos", z_slide_pos);

                    world_aspect.addComponent<mage::transform::SyncVarValueMatrixSource>("x_slide_pos_matrix_source", &time_aspect.getComponent<SyncVariable>("x_slide_pos")->getPurpose());
                    world_aspect.addComponent<mage::transform::SyncVarValueMatrixSource>("y_slide_pos_matrix_source", &time_aspect.getComponent<SyncVariable>("y_slide_pos")->getPurpose());
                    world_aspect.addComponent<mage::transform::SyncVarValueMatrixSource>("z_slide_pos_matrix_source", &time_aspect.getComponent<SyncVariable>("z_slide_pos")->getPurpose());

                    mage::transform::MatrixFactory slider_matrix_factory("translation");

                    slider_matrix_factory.setXSource(&world_aspect.getComponent<mage::transform::SyncVarValueMatrixSource>("x_slide_pos_matrix_source")->getPurpose());
                    slider_matrix_factory.setYSource(&world_aspect.getComponent<mage::transform::SyncVarValueMatrixSource>("y_slide_pos_matrix_source")->getPurpose());
                    slider_matrix_factory.setZSource(&world_aspect.getComponent<mage::transform::SyncVarValueMatrixSource>("z_slide_pos_matrix_source")->getPurpose());

                    world_aspect.addComponent<mage::transform::MatrixFactory>("slider_matrix_factory", slider_matrix_factory);

                    world_aspect.addComponent<transform::Animator>("slider", transform::Animator
                    (
                        {
                            {"sliderJointAnim.output", "slider_output"},
                            {"sliderJointAnim.matrixFactory", "slider_matrix_factory"},
                        },
                        helpers::makeSliderJointAnimator())
                    );
                }

                // if no helper, decode matrix_factory
                else if ("" == p_animator.helper)
                {
                    world_aspect.addComponent<transform::WorldPosition>("position");

                    std::vector<mage::transform::MatrixFactory> mf_stack;

                    const auto& generators{ std::move(p_generators) };

                    for (const auto& json_mf : p_animator.matrix_factory_chain)
                    {
                        const auto mf{ process_matrixfactory_fromjson(json_mf, world_aspect, time_aspect, generators) };
                        mf_stack.push_back(mf);
                    }

                    if (0 == mf_stack.size())
                    {
                        _EXCEPTION("need some matrix factory in animator");
                    }

                    world_aspect.addComponent<std::vector<mage::transform::MatrixFactory>>("mf_stack", mf_stack);

                    world_aspect.addComponent<transform::Animator>(p_animator.descr, transform::Animator
                    (
                        {},
                        [=](const core::ComponentContainer& p_world_aspect,
                            const core::ComponentContainer& p_time_aspect,
                            const transform::WorldPosition&,
                            const std::unordered_map<std::string, std::string>&)
                        {
                            auto& mf_stack{ p_world_aspect.getComponent<std::vector<mage::transform::MatrixFactory>>("mf_stack")->getPurpose()};
                            transform::MatrixChain mc;

                            for (auto& mf : mf_stack)
                            {
                                const auto result_mat{ mf.getResult() };
                                mc.pushMatrix(result_mat);
                            }

                            mc.buildResult();

                            transform::WorldPosition& wp{ p_world_aspect.getComponent<transform::WorldPosition>("position")->getPurpose() };
                            wp.local_pos = wp.local_pos * mc.getResultTransform();
                        }
                    ));
                }

                // Resource Aspect

                // meshe resource ?
                if ("" != p_node.resource_aspect.meshe.descr)
                {
                    resource_aspect.addComponent< std::pair<std::pair<std::string, std::string>, TriangleMeshe>>("meshe", std::make_pair(std::make_pair(p_node.resource_aspect.meshe.meshe_id, p_node.resource_aspect.meshe.filename), TriangleMeshe()));
                }


                const bool skinning_tag{ mage::helpers::checkTag(entity, "#skinning") };

                if(skinning_tag)
                {
                    auto& meshe_animations_aspect{ entity->makeAspect(core::animationsAspect::id) };
                    meshe_animations_aspect.addComponent<int>("eg.std.animationbonesArrayArgIndex", 0);


                    meshe_animations_aspect.addComponent<std::list<std::string>>("eg.std.animationsIdList");
                    meshe_animations_aspect.addComponent<std::list<std::pair<std::string, AnimationKeys>>>("eg.std.animationsList");

                    meshe_animations_aspect.addComponent<core::TimeMark>("eg.std.animationsTimeMark", TimeControl::getInstance()->buildTimeMark());

                    meshe_animations_aspect.addComponent<std::string>("eg.std.currentAnimationId");
                    meshe_animations_aspect.addComponent<AnimationKeys>("eg.std.currentAnimation");


                    meshe_animations_aspect.addComponent<double>("eg.std.currentAnimationTicksDuration");
                    meshe_animations_aspect.addComponent<double>("eg.std.currentAnimationSecondsDuration");
                    meshe_animations_aspect.addComponent<double>("eg.std.currentAnimationTicksProgress");
                    meshe_animations_aspect.addComponent<double>("eg.std.currentAnimationSecondsProgress");

                    meshe_animations_aspect.addComponent<std::vector<std::pair<std::string, Shader>*>>("target_vshaders");
				}



                register_scene_entity(entity);

    
                if (p_node.channels.configs.size() > 0) // store only entites that can be "rendered" -> those with number of channels > 0
                {
                    if (m_entity_renderings.count(entity_id) > 0)
                    {
                        _EXCEPTION("Already registered " + entity_id);
                    }
                    else
                    {
                        EntityRendering rendering_infos(p_node.channels);
                        m_entity_renderings[entity_id] = rendering_infos;
                    }
                }
            }

            // recursive call
            for (auto& e : p_node.subs)
            {
                browseHierarchy(e, entity_id, e.world_aspect.animator);
            }
        }
    };

    for (const auto& e : sgc.subs)
    {
        browseHierarchy(e, p_parentEntityId, p_animator);
    }
}


void StreamerSystem::registerEntity(core::Entity* p_entity)
{
    if (!p_entity->hasAspect(core::streamingAspect::id))
    {
		_EXCEPTION("Entity " + p_entity->getId() + " has no streaming aspect");
    }

    const std::string entity_id{ p_entity->getId() };

    
    ///////// Create time aspect
    auto& time_aspect{ p_entity->makeAspect(core::timeAspect::id) };




	///////// Streaming aspect
	
    auto& streaming_aspect{ p_entity->aspectAccess(core::streamingAspect::id) };
    m_objects_sizes[entity_id] = streaming_aspect.getComponent<double>("meshe_size")->getPurpose();

    const std::vector <std::string> rendergraph_parts{ streaming_aspect.getComponent<std::vector<std::string>>("rendergraph_parts")->getPurpose() };
    for (size_t i = 0; i < rendergraph_parts.size(); i++)
    {
        m_scene_entities_rg_parts[entity_id].insert(rendergraph_parts[i]);
    }

	///////// Streaming aspect - json file 
	//const std::string& json_file{ streaming_aspect.getComponent<std::string>("json_file")->getPurpose() };

    const auto json_file_comp{ streaming_aspect.getComponent<std::string>("json_file") };
    if (json_file_comp)
    {
		const std::string& json_file{ json_file_comp->getPurpose() };

        mage::core::FileContent<char> entityFileContent("./module_streamed_anims_config/" + json_file + ".json");
        entityFileContent.load();
        const std::string json_source{ entityFileContent.getData() };
        json::ScenegraphEntitiesCollection sgc;
        JS::ParseContext parseContext(json_source);
        if (parseContext.parseTo(sgc) != JS::Error::NoError)
        {
            const auto errorStr{ parseContext.makeErrorString() };
            _EXCEPTION("Cannot parse scenegraph entity: " + errorStr);
        }
        const json::ScenegraphEntity sge{ sgc.subs.at(0) };

        if(sge.resource_aspect.meshe.filename != "")
        {
            auto& resource_aspect{ p_entity->makeAspect(core::resourcesAspect::id) };
		    resource_aspect.addComponent< std::pair<std::pair<std::string, std::string>, TriangleMeshe>>("meshe", std::make_pair(std::make_pair(sge.resource_aspect.meshe.meshe_id, sge.resource_aspect.meshe.filename), TriangleMeshe()));
        }

        if (sge.channels.configs.size() > 0) // store only entites that can be "rendered" -> those with number of channels > 0
        {
            if (m_entity_renderings.count(entity_id) > 0)
            {
                _EXCEPTION("Already registered " + entity_id);
            }
            else
            {
                EntityRendering rendering_infos(sge.channels);
                m_entity_renderings[entity_id] = rendering_infos;
            }
        }
    }

    //////////////////////////////////////////////////////////////////

    register_scene_entity(p_entity);


    //////////////////////////////////////////////////////////////////

	auto& tags_aspect{ p_entity->aspectAccess(core::tagsAspect::id) };
    tags_aspect.addComponent<core::tagsAspect::GraphDomain>("domain", core::tagsAspect::GraphDomain::SCENEGRAPH);

	auto& world_aspect{ p_entity->aspectAccess(core::worldAspect::id) };
    world_aspect.addComponent<transform::WorldPosition>("position");


	/////////// Skinning aspect
    const bool skinning_tag{ mage::helpers::checkTag(p_entity, "#skinning") };
    if (skinning_tag)
    {
        auto& meshe_animations_aspect{ p_entity->makeAspect(core::animationsAspect::id) };
        meshe_animations_aspect.addComponent<int>("eg.std.animationbonesArrayArgIndex", 0);


        meshe_animations_aspect.addComponent<std::list<std::string>>("eg.std.animationsIdList");
        meshe_animations_aspect.addComponent<std::list<std::pair<std::string, AnimationKeys>>>("eg.std.animationsList");

        meshe_animations_aspect.addComponent<core::TimeMark>("eg.std.animationsTimeMark", TimeControl::getInstance()->buildTimeMark());

        meshe_animations_aspect.addComponent<std::string>("eg.std.currentAnimationId");
        meshe_animations_aspect.addComponent<AnimationKeys>("eg.std.currentAnimation");


        meshe_animations_aspect.addComponent<double>("eg.std.currentAnimationTicksDuration");
        meshe_animations_aspect.addComponent<double>("eg.std.currentAnimationSecondsDuration");
        meshe_animations_aspect.addComponent<double>("eg.std.currentAnimationTicksProgress");
        meshe_animations_aspect.addComponent<double>("eg.std.currentAnimationSecondsProgress");

        meshe_animations_aspect.addComponent<std::vector<std::pair<std::string, Shader>*>>("target_vshaders");
    }
}


void StreamerSystem::register_scene_entity(mage::core::Entity* p_entity)
{
    const auto entity_id{ p_entity->getId() };

    if (m_scene_entities.count(entity_id) > 0)
    {
        _EXCEPTION("Already registered " + entity_id);
    }
    else
    {
        m_scene_entities[entity_id] = p_entity;
    }
}

void StreamerSystem::buildViewgroup(const std::string& p_jsonsource, int p_renderingQueueSystemSlot, int p_resourceSystemSlot)
{
    json::ViewGroup vg;

    JS::ParseContext parseContext(p_jsonsource);
    if (parseContext.parseTo(vg) != JS::Error::NoError)
    {
        const auto errorStr{ parseContext.makeErrorString() };
        _EXCEPTION("Cannot parse scenegraph: " + errorStr);
    }

    if (m_rendergraphpart_data.count(vg.name) > 0)
    {
        _EXCEPTION("Already registered " + vg.name);
    }

    auto renderingQueueSystemInstance{ dynamic_cast<mage::RenderingQueueSystem*>(SystemEngine::getInstance()->getSystem(p_renderingQueueSystemSlot))};

    renderingQueueSystemInstance->createViewGroup(vg.name);

    std::unordered_set<std::string> queues_id_list;
    for (const auto& e : vg.queue_entities)
    {
        queues_id_list.insert(e);
    }

    renderingQueueSystemInstance->addQueuesToViewGroup(vg.name, queues_id_list);

    m_rendergraphpart_data[vg.name].viewgroup = vg;

    init_XTree(m_rendergraphpart_data.at(vg.name));

    m_renderingQueueSystemSlot = p_renderingQueueSystemSlot;
    m_resourceSystemSlot = p_resourceSystemSlot;
}

core::SyncVariable StreamerSystem::build_syncvariable_fromjson(const json::SyncVariable& p_syncvar)
{
    std::unordered_map<std::string, core::SyncVariable::State> aig_state
    {
        {"OFF", core::SyncVariable::State::OFF },
        {"ON", core::SyncVariable::State::ON }
    };

    std::unordered_map<std::string, core::SyncVariable::Type> aig_type
    {
        {"ANGLE", core::SyncVariable::Type::ANGLE },
        {"POSITION", core::SyncVariable::Type::POSITION }
    };

    std::unordered_map<std::string, core::SyncVariable::Direction> aig_direction
    {
        {"INC", core::SyncVariable::Direction::INC },
        {"DEC", core::SyncVariable::Direction::DEC },
        {"ZERO", core::SyncVariable::Direction::ZERO }
    };

    std::unordered_map<std::string, core::SyncVariable::BoundariesManagement> aig_management
    {
        {"MIRROR", core::SyncVariable::BoundariesManagement::MIRROR },
        {"STOP", core::SyncVariable::BoundariesManagement::STOP },
        {"WRAP", core::SyncVariable::BoundariesManagement::WRAP },
    };

    core::SyncVariable sync_variable(aig_type.at(p_syncvar.type), p_syncvar.step, aig_direction.at(p_syncvar.direction),
                                        p_syncvar.initial_value, core::SyncVariable::Boundaries{ p_syncvar.min, p_syncvar.max },
                                        aig_management.at(p_syncvar.management));

    sync_variable.state = aig_state.at(p_syncvar.initial_state);

    return sync_variable;
}

mage::transform::MatrixFactory StreamerSystem::process_matrixfactory_fromjson(const json::MatrixFactory& p_json_matrix_factory, 
                                                                                    mage::core::ComponentContainer& p_world_aspect, 
                                                                                    mage::core::ComponentContainer& p_time_aspect,
                                                                                    const std::unordered_map<std::string, std::unique_ptr<IValueGenerator>>& p_generators)
{
    mage::transform::MatrixFactory matrix_factory(p_json_matrix_factory.type);

    if ("" != p_json_matrix_factory.xyzw_datacloud_value.descr)
    {
        p_world_aspect.addComponent<mage::transform::DatacloudValueMatrixSource<core::maths::Real4Vector>>(p_json_matrix_factory.xyzw_datacloud_value.descr,
            p_json_matrix_factory.xyzw_datacloud_value.var_name);

        matrix_factory.setXYZWSource(&p_world_aspect.getComponent<mage::transform::DatacloudValueMatrixSource<core::maths::Real4Vector>>(p_json_matrix_factory.xyzw_datacloud_value.descr)->getPurpose());
    }
    else if ("" != p_json_matrix_factory.xyzw_direct_value.descr)
    {
        p_world_aspect.addComponent<mage::transform::DirectValueMatrixSource<core::maths::Real4Vector>>(p_json_matrix_factory.xyzw_direct_value.descr,
            core::maths::Real4Vector(p_json_matrix_factory.xyzw_direct_value.x,
                p_json_matrix_factory.xyzw_direct_value.y,
                p_json_matrix_factory.xyzw_direct_value.z,
                p_json_matrix_factory.xyzw_direct_value.w));

        matrix_factory.setXYZWSource(&p_world_aspect.getComponent<mage::transform::DirectValueMatrixSource<core::maths::Real4Vector>>(p_json_matrix_factory.xyzw_direct_value.descr)->getPurpose());
    }
    else
    {
        if ("" != p_json_matrix_factory.xyz_datacloud_value.descr)
        {
            p_world_aspect.addComponent<mage::transform::DatacloudValueMatrixSource<core::maths::Real3Vector>>(p_json_matrix_factory.xyz_datacloud_value.descr,
                p_json_matrix_factory.xyz_datacloud_value.var_name);

            matrix_factory.setXYZSource(&p_world_aspect.getComponent<mage::transform::DatacloudValueMatrixSource<core::maths::Real3Vector>>(p_json_matrix_factory.xyz_datacloud_value.descr)->getPurpose());

            // W
            if ("" != p_json_matrix_factory.w_datacloud_value.descr)
            {
                p_world_aspect.addComponent<mage::transform::DatacloudValueMatrixSource<double>>(p_json_matrix_factory.w_datacloud_value.descr, p_json_matrix_factory.w_datacloud_value.var_name);
                matrix_factory.setWSource(&p_world_aspect.getComponent<mage::transform::DatacloudValueMatrixSource<double>>(p_json_matrix_factory.w_datacloud_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.w_syncvar_value.descr)
            {
                const auto sync_var{ build_syncvariable_fromjson(p_json_matrix_factory.w_syncvar_value.sync_var) };

                const std::string sync_var_name{ p_json_matrix_factory.w_syncvar_value.descr + " sync_var" };
                p_time_aspect.addComponent<SyncVariable>(sync_var_name, sync_var);

                p_world_aspect.addComponent<mage::transform::SyncVarValueMatrixSource>(p_json_matrix_factory.w_syncvar_value.descr, &p_time_aspect.getComponent<SyncVariable>(sync_var_name)->getPurpose());
                matrix_factory.setWSource(&p_world_aspect.getComponent<mage::transform::SyncVarValueMatrixSource>(p_json_matrix_factory.w_syncvar_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.w_direct_value.descr)
            {
                p_world_aspect.addComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.w_direct_value.descr, p_json_matrix_factory.w_direct_value.value);
                matrix_factory.setWSource(&p_world_aspect.getComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.w_direct_value.descr)->getPurpose());
            }
        }
        else if ("" != p_json_matrix_factory.xyz_direct_value.descr)
        {
            p_world_aspect.addComponent<mage::transform::DirectValueMatrixSource<core::maths::Real3Vector>>(p_json_matrix_factory.xyz_direct_value.descr,
                core::maths::Real3Vector(p_json_matrix_factory.xyzw_direct_value.x,
                    p_json_matrix_factory.xyzw_direct_value.y,
                    p_json_matrix_factory.xyzw_direct_value.z));

            matrix_factory.setXYZSource(&p_world_aspect.getComponent<mage::transform::DirectValueMatrixSource<core::maths::Real3Vector>>(p_json_matrix_factory.xyz_datacloud_value.descr)->getPurpose());

            // W
            if ("" != p_json_matrix_factory.w_datacloud_value.descr)
            {
                p_world_aspect.addComponent<mage::transform::DatacloudValueMatrixSource<double>>(p_json_matrix_factory.w_datacloud_value.descr, p_json_matrix_factory.w_datacloud_value.var_name);
                matrix_factory.setWSource(&p_world_aspect.getComponent<mage::transform::DatacloudValueMatrixSource<double>>(p_json_matrix_factory.w_datacloud_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.w_syncvar_value.descr)
            {
                const auto sync_var{ build_syncvariable_fromjson(p_json_matrix_factory.w_syncvar_value.sync_var) };

                const std::string sync_var_name{ p_json_matrix_factory.w_syncvar_value.descr + " sync_var" };
                p_time_aspect.addComponent<SyncVariable>(sync_var_name, sync_var);

                p_world_aspect.addComponent<mage::transform::SyncVarValueMatrixSource>(p_json_matrix_factory.w_syncvar_value.descr, &p_time_aspect.getComponent<SyncVariable>(sync_var_name)->getPurpose());
                matrix_factory.setWSource(&p_world_aspect.getComponent<mage::transform::SyncVarValueMatrixSource>(p_json_matrix_factory.w_syncvar_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.w_direct_value.descr)
            {
                p_world_aspect.addComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.w_direct_value.descr, p_json_matrix_factory.w_direct_value.value);
                matrix_factory.setWSource(&p_world_aspect.getComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.w_direct_value.descr)->getPurpose());
            }
        }
        else
        {
            // X
            if ("" != p_json_matrix_factory.x_datacloud_value.descr)
            {
                p_world_aspect.addComponent<mage::transform::DatacloudValueMatrixSource<double>>(p_json_matrix_factory.x_datacloud_value.descr, p_json_matrix_factory.x_datacloud_value.var_name);
                matrix_factory.setXSource(&p_world_aspect.getComponent<mage::transform::DatacloudValueMatrixSource<double>>(p_json_matrix_factory.x_datacloud_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.x_syncvar_value.descr)
            {
                const auto sync_var{ build_syncvariable_fromjson(p_json_matrix_factory.x_syncvar_value.sync_var) };

                const std::string sync_var_name{ p_json_matrix_factory.x_syncvar_value.descr + " sync_var" };
                p_time_aspect.addComponent<SyncVariable>(sync_var_name, sync_var);

                p_world_aspect.addComponent<mage::transform::SyncVarValueMatrixSource>(p_json_matrix_factory.x_syncvar_value.descr, &p_time_aspect.getComponent<SyncVariable>(sync_var_name)->getPurpose());
                matrix_factory.setXSource(&p_world_aspect.getComponent<mage::transform::SyncVarValueMatrixSource>(p_json_matrix_factory.x_syncvar_value.descr)->getPurpose());

            }
            else if ("" != p_json_matrix_factory.x_direct_value.descr)
            {
                p_world_aspect.addComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.x_direct_value.descr, p_json_matrix_factory.x_direct_value.value);
                matrix_factory.setXSource(&p_world_aspect.getComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.x_direct_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.x_generated_value.descr)
            {
                double value = p_generators.at(p_json_matrix_factory.x_generated_value.descr)->generateValue();

                p_world_aspect.addComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.x_generated_value.descr, value);
                matrix_factory.setXSource(&p_world_aspect.getComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.x_generated_value.descr)->getPurpose());
            }

            // Y
            if ("" != p_json_matrix_factory.y_datacloud_value.descr)
            {
                p_world_aspect.addComponent<mage::transform::DatacloudValueMatrixSource<double>>(p_json_matrix_factory.y_datacloud_value.descr, p_json_matrix_factory.y_datacloud_value.var_name);
                matrix_factory.setYSource(&p_world_aspect.getComponent<mage::transform::DatacloudValueMatrixSource<double>>(p_json_matrix_factory.y_datacloud_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.y_syncvar_value.descr)
            {
                const auto sync_var{ build_syncvariable_fromjson(p_json_matrix_factory.y_syncvar_value.sync_var) };

                const std::string sync_var_name{ p_json_matrix_factory.y_syncvar_value.descr + " sync_var" };
                p_time_aspect.addComponent<SyncVariable>(sync_var_name, sync_var);

                p_world_aspect.addComponent<mage::transform::SyncVarValueMatrixSource>(p_json_matrix_factory.y_syncvar_value.descr, &p_time_aspect.getComponent<SyncVariable>(sync_var_name)->getPurpose());
                matrix_factory.setYSource(&p_world_aspect.getComponent<mage::transform::SyncVarValueMatrixSource>(p_json_matrix_factory.y_syncvar_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.y_direct_value.descr)
            {
                p_world_aspect.addComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.y_direct_value.descr, p_json_matrix_factory.y_direct_value.value);
                matrix_factory.setYSource(&p_world_aspect.getComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.y_direct_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.y_generated_value.descr)
            {
                double value = p_generators.at(p_json_matrix_factory.y_generated_value.descr)->generateValue();

                p_world_aspect.addComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.y_generated_value.descr, value);
                matrix_factory.setYSource(&p_world_aspect.getComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.y_generated_value.descr)->getPurpose());
            }


            // Z
            if ("" != p_json_matrix_factory.z_datacloud_value.descr)
            {
                p_world_aspect.addComponent<mage::transform::DatacloudValueMatrixSource<double>>(p_json_matrix_factory.z_datacloud_value.descr, p_json_matrix_factory.z_datacloud_value.var_name);
                matrix_factory.setZSource(&p_world_aspect.getComponent<mage::transform::DatacloudValueMatrixSource<double>>(p_json_matrix_factory.z_datacloud_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.z_syncvar_value.descr)
            {
                const auto sync_var{ build_syncvariable_fromjson(p_json_matrix_factory.z_syncvar_value.sync_var) };

                const std::string sync_var_name{ p_json_matrix_factory.z_syncvar_value.descr + " sync_var" };
                p_time_aspect.addComponent<SyncVariable>(sync_var_name, sync_var);

                p_world_aspect.addComponent<mage::transform::SyncVarValueMatrixSource>(p_json_matrix_factory.z_syncvar_value.descr, &p_time_aspect.getComponent<SyncVariable>(sync_var_name)->getPurpose());
                matrix_factory.setZSource(&p_world_aspect.getComponent<mage::transform::SyncVarValueMatrixSource>(p_json_matrix_factory.z_syncvar_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.z_direct_value.descr)
            {
                p_world_aspect.addComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.z_direct_value.descr, p_json_matrix_factory.z_direct_value.value);
                matrix_factory.setZSource(&p_world_aspect.getComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.z_direct_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.z_generated_value.descr)
            {
                double value = p_generators.at(p_json_matrix_factory.z_generated_value.descr)->generateValue();

                p_world_aspect.addComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.z_generated_value.descr, value);
                matrix_factory.setZSource(&p_world_aspect.getComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.z_generated_value.descr)->getPurpose());
            }


            // W
            if ("" != p_json_matrix_factory.w_datacloud_value.descr)
            {
                p_world_aspect.addComponent<mage::transform::DatacloudValueMatrixSource<double>>(p_json_matrix_factory.w_datacloud_value.descr, p_json_matrix_factory.w_datacloud_value.var_name);
                matrix_factory.setWSource(&p_world_aspect.getComponent<mage::transform::DatacloudValueMatrixSource<double>>(p_json_matrix_factory.w_datacloud_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.w_syncvar_value.descr)
            {
                const auto sync_var{ build_syncvariable_fromjson(p_json_matrix_factory.w_syncvar_value.sync_var) };

                const std::string sync_var_name{ p_json_matrix_factory.w_syncvar_value.descr + " sync_var" };
                p_time_aspect.addComponent<SyncVariable>(sync_var_name, sync_var);

                p_world_aspect.addComponent<mage::transform::SyncVarValueMatrixSource>(p_json_matrix_factory.w_syncvar_value.descr, &p_time_aspect.getComponent<SyncVariable>(sync_var_name)->getPurpose());
                matrix_factory.setWSource(&p_world_aspect.getComponent<mage::transform::SyncVarValueMatrixSource>(p_json_matrix_factory.w_syncvar_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.w_direct_value.descr)
            {
                p_world_aspect.addComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.w_direct_value.descr, p_json_matrix_factory.w_direct_value.value);
                matrix_factory.setWSource(&p_world_aspect.getComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.w_direct_value.descr)->getPurpose());
            }
            else if ("" != p_json_matrix_factory.w_generated_value.descr)
            {
                double value = p_generators.at(p_json_matrix_factory.w_generated_value.descr)->generateValue();

                p_world_aspect.addComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.w_generated_value.descr, value);
                matrix_factory.setWSource(&p_world_aspect.getComponent<mage::transform::DirectValueMatrixSource<double>>(p_json_matrix_factory.w_generated_value.descr)->getPurpose());
            }

        }
    }
    return matrix_factory;
}

void StreamerSystem::init_values_generator_from_matrix_factory(const std::vector<json::MatrixFactory>& p_mfs_chain, std::unordered_map<std::string,std::unique_ptr<IValueGenerator>>& p_generators)
{
    for (const auto& json_matrix_factory : p_mfs_chain)
    {
        if ("" != json_matrix_factory.x_generated_value.descr)
        {
            if ("increment" == json_matrix_factory.x_generated_value.value_generator.type)
            {
                p_generators[json_matrix_factory.x_generated_value.descr] = std::make_unique<IncrementalValueGenerator>(json_matrix_factory.x_generated_value.value_generator.increment_init_value, 
                                                                                                                        json_matrix_factory.x_generated_value.value_generator.increment_step);
            }
            else if ("rand" == json_matrix_factory.x_generated_value.value_generator.type)
            {                
                p_generators[json_matrix_factory.x_generated_value.descr] = std::make_unique<RandomValueGenerator>(json_matrix_factory.x_generated_value.value_generator.rand_seed,
                                                                                                                    json_matrix_factory.x_generated_value.value_generator.rand_interval_min,
                                                                                                                    json_matrix_factory.x_generated_value.value_generator.rand_distribution_type,
                                                                                                                    json_matrix_factory.x_generated_value.value_generator.rand_distribution_arguments);
            }
        }

        if ("" != json_matrix_factory.y_generated_value.descr)
        {
            if ("increment" == json_matrix_factory.y_generated_value.value_generator.type)
            {
                p_generators[json_matrix_factory.y_generated_value.descr] = std::make_unique<IncrementalValueGenerator>(json_matrix_factory.y_generated_value.value_generator.increment_init_value, 
                                                                                                                        json_matrix_factory.y_generated_value.value_generator.increment_step);
            }
            else if ("rand" == json_matrix_factory.y_generated_value.value_generator.type)
            {
                p_generators[json_matrix_factory.y_generated_value.descr] = std::make_unique<RandomValueGenerator>(json_matrix_factory.y_generated_value.value_generator.rand_seed,
                                                                                                                    json_matrix_factory.y_generated_value.value_generator.rand_interval_min,
                                                                                                                    json_matrix_factory.y_generated_value.value_generator.rand_distribution_type,
                                                                                                                    json_matrix_factory.y_generated_value.value_generator.rand_distribution_arguments);
            }
        }

        if ("" != json_matrix_factory.z_generated_value.descr)
        {
            if ("increment" == json_matrix_factory.z_generated_value.value_generator.type)
            {
                p_generators[json_matrix_factory.z_generated_value.descr] = std::make_unique<IncrementalValueGenerator>(json_matrix_factory.z_generated_value.value_generator.increment_init_value, 
                                                                                                                        json_matrix_factory.z_generated_value.value_generator.increment_step);
            }
            else if ("rand" == json_matrix_factory.z_generated_value.value_generator.type)
            {
                p_generators[json_matrix_factory.z_generated_value.descr] = std::make_unique<RandomValueGenerator>(json_matrix_factory.z_generated_value.value_generator.rand_seed,
                                                                                                                    json_matrix_factory.z_generated_value.value_generator.rand_interval_min,
                                                                                                                    json_matrix_factory.z_generated_value.value_generator.rand_distribution_type,
                                                                                                                    json_matrix_factory.z_generated_value.value_generator.rand_distribution_arguments);
            }
        }

        if ("" != json_matrix_factory.w_generated_value.descr)
        {
            if ("increment" == json_matrix_factory.w_generated_value.value_generator.type)
            {
                p_generators[json_matrix_factory.w_generated_value.descr] = std::make_unique<IncrementalValueGenerator>(json_matrix_factory.w_generated_value.value_generator.increment_init_value, 
                                                                                                                        json_matrix_factory.w_generated_value.value_generator.increment_step);
            }
            else if ("rand" == json_matrix_factory.w_generated_value.value_generator.type)
            {
                p_generators[json_matrix_factory.w_generated_value.descr] = std::make_unique<RandomValueGenerator>(json_matrix_factory.w_generated_value.value_generator.rand_seed,
                                                                                                                    json_matrix_factory.w_generated_value.value_generator.rand_interval_min,
                                                                                                                    json_matrix_factory.w_generated_value.value_generator.rand_distribution_type,
                                                                                                                    json_matrix_factory.w_generated_value.value_generator.rand_distribution_arguments);

            }
        }
    }
}

void StreamerSystem::requestEntityRendering(const std::string& p_entity_id, bool p_render_it)
{
    if (m_entity_renderings.count(p_entity_id))
    {
        m_entity_renderings.at(p_entity_id).m_request_rendering = p_render_it;
    }
    else
    {
        _EXCEPTION("Unknown entity id : " + p_entity_id);
    }
}

void StreamerSystem::register_to_queues(const json::Channels& p_channels, mage::core::Entity* p_entity)
{

    if(p_entity->getId() == "wireframesquare_Entity")
    {
        _asm nop
	}

    const auto renderingHelper{ mage::helpers::RenderingChannels::getInstance() };

    const std::unordered_map<std::string, rendering::RenderState::Operation> rs_op_aig
    {
        { "SETCULLING", rendering::RenderState::Operation::SETCULLING },
        { "ENABLEZBUFFER", rendering::RenderState::Operation::ENABLEZBUFFER },
        { "SETTEXTUREFILTERTYPE", rendering::RenderState::Operation::SETTEXTUREFILTERTYPE },
        { "SETVERTEXTEXTUREFILTERTYPE", rendering::RenderState::Operation::SETVERTEXTEXTUREFILTERTYPE },
        { "SETFILLMODE", rendering::RenderState::Operation::SETFILLMODE },
        { "ALPHABLENDENABLE", rendering::RenderState::Operation::ALPHABLENDENABLE },
        { "ALPHABLENDOP", rendering::RenderState::Operation::ALPHABLENDOP },
        { "ALPHABLENDFUNC", rendering::RenderState::Operation::ALPHABLENDFUNC },
        { "ALPHABLENDDEST", rendering::RenderState::Operation::ALPHABLENDDEST },
        { "ALPHABLENDSRC", rendering::RenderState::Operation::ALPHABLENDSRC },
    };

    helpers::ChannelsRendering channelsRendering;

    const std::unordered_map<std::string, helpers::ChannelConfig>& default_channel_configs_list{ renderingHelper->getPassConfigsList() };

    for (const auto& config : p_channels.configs)
    {  
        for (const auto& e : default_channel_configs_list)
        {
            if (m_scene_entities_rg_parts.at(p_entity->getId()).count(e.first) > 0 && e.second.rendering_channel_type == config.rendering_channel_type)
            {
                helpers::ChannelConfig default_channel_config{ renderingHelper->getChannelConfig(e.second.queue_entity_id) };

                // manage shaders
                default_channel_config.vshader = config.vshader;
                default_channel_config.pshader = config.pshader;

                // manage renderstates
                // TODO : extended arguments management missing !!!!

                for (const auto& rs_json : config.rs_list)
                {
                    const rendering::RenderState::Operation rs_json_ope{ rs_op_aig.at(rs_json.operation) };

                    bool found_ope{ false };

                    for (auto& rs : default_channel_config.rs_list)
                    {
                        if (rs.getOperation() == rs_json_ope)
                        {
                            found_ope = true;

                            // if exists by default and arg is different, update it
                            if (rs.getArg() != rs_json.argument)
                            {
                                rs.setArg(rs_json.argument);
                            }
                            break;
                        }
                    }

                    if (!found_ope)
                    {
                        // rs ope defined from json not found in default config, so add it

                        rendering::RenderState rs;

                        rs.setOperation(rs_json_ope);
                        rs.setArg(rs_json.argument);

                        default_channel_config.rs_list.push_back(rs);
                    }
                }

                // manage textures files
                for (const auto& texturefile_json : config.textures_files_list)
                {
                    default_channel_config.textures_files_list.push_back(std::make_pair(texturefile_json.stage, std::make_pair(texturefile_json.filename, Texture())));
                }

                // manage rendering order
                if (config.rendering_order != -1)
                {
                    default_channel_config.rendering_order = config.rendering_order;
                }

                // shadows rendering if applicable

                if (m_shadows_rendered)
                {
                    if (e.second.queue_entity_id == "ShadowsChannelScene_Entity")
                    {                       
                        auto& shadowMapNode{ m_entitygraph.node("ShadowMapTarget_Entity") };
                        const auto shadowmap_texture_entity{ shadowMapNode.data() };
                        auto& sm_resource_aspect{ shadowmap_texture_entity->aspectAccess(core::resourcesAspect::id) };
                        std::pair<size_t, Texture>* sm_texture_ptr{ &sm_resource_aspect.getComponent<std::pair<size_t, Texture>>("standalone_rendering_target_texture")->getPurpose() };

                        default_channel_config.textures_ptr_list = { sm_texture_ptr };
                    }
                }

                default_channel_config.queue_entity_id = e.second.queue_entity_id;
                channelsRendering.configs[e.second.queue_entity_id] = default_channel_config;

                _MAGE_TRACE(m_localLogger, "register_to_queues Entity " + p_entity->getId() + " for queue " + e.second.queue_entity_id + " " + e.first);
            }
        }
    }
   
    for (const auto& pass_vshader_param : p_channels.vertex_shaders_params)
    {
        for (const auto& e : default_channel_configs_list)
        {
            if (e.second.rendering_channel_type == pass_vshader_param.rendering_channel_type)
            {
                for (const auto vshader_param : pass_vshader_param.shaders_params)
                {
                    channelsRendering.vertex_shaders_params[e.second.queue_entity_id].push_back(std::make_pair(vshader_param.datacloud_name, vshader_param.param_name));
                }
            }
        }
    }

    for (const auto& pass_pshader_param : p_channels.pixel_shaders_params)
    {
        for (const auto& e : default_channel_configs_list)
        {
            if (e.second.rendering_channel_type == pass_pshader_param.rendering_channel_type)
            {
                for (const auto pshader_param : pass_pshader_param.shaders_params)
                {
                    channelsRendering.pixel_shaders_params[e.second.queue_entity_id].push_back(std::make_pair(pshader_param.datacloud_name, pshader_param.param_name));
                }
            }
        }
    }

    if (p_entity->getId() == "lines_wireframesquare_Entity")
    {
        _asm nop
    }

    const auto rendering_proxies{ renderingHelper->registerToQueues(m_entitygraph, p_entity, channelsRendering) };

    m_rendering_proxies[p_entity->getId()] = rendering_proxies;
}

void StreamerSystem::unregister_from_queues(mage::core::Entity* p_entity)
{
    const auto rendering_proxies = m_rendering_proxies.at(p_entity->getId());
    
    _MAGE_TRACE(m_localLogger, "unregister_from_queues Entity " + p_entity->getId());
    for(auto& e : rendering_proxies)
    {
        _MAGE_TRACE(m_localLogger, "    -> for queue " + e.first);
	}

    const auto renderingHelper{ mage::helpers::RenderingChannels::getInstance() };
    renderingHelper->unregisterFromQueues(m_entitygraph, p_entity, rendering_proxies);

    m_rendering_proxies.erase(p_entity->getId());
}


bool StreamerSystem::is_inside_quadtreenode(const SceneQuadTreeNode& p_qtn, const core::maths::Matrix& p_global_pos)
{
    bool inside{ false };

    Real2Vector object_pos(p_global_pos(3, 0), p_global_pos(3, 2));

    if (p_qtn.xz_min.x() <= object_pos.x() && object_pos.x() < p_qtn.xz_max.x() &&
        p_qtn.xz_min.y() <= object_pos.y() && object_pos.y() < p_qtn.xz_max.y())
    {
        inside = true;
    }
    return inside;
}

bool StreamerSystem::is_inside_octreenode(const SceneOctreeNode& p_otn, const core::maths::Matrix& p_global_pos)
{
    bool inside{ false };

    Real3Vector object_pos(p_global_pos(3, 0), p_global_pos(3, 1), p_global_pos(3, 2));

    if (p_otn.xyz_min.x() <= object_pos.x() && object_pos.x() < p_otn.xyz_max.x() &&
        p_otn.xyz_min.y() <= object_pos.y() && object_pos.y() < p_otn.xyz_max.y() &&
        p_otn.xyz_min.z() <= object_pos.z() && object_pos.z() < p_otn.xyz_max.z())
    {
        inside = true;
    }
    return inside;
}

void StreamerSystem::dumpXTree()
{
    _MAGE_DEBUG(m_localLogger, ">>>>>>>>>>>>>>> XTREE DUMP BEGIN <<<<<<<<<<<<<<<<<<<<<<<<")

    for (const auto& rgpd : m_rendergraphpart_data)
    {
        _MAGE_DEBUG(m_localLogger, "for ViewGroup " + rgpd.first)

        if (XtreeType::QUADTREE == m_configuration.xtree_type)
        {
            rgpd.second.quadtree_root->traverse([&](const SceneQuadTreeNode& p_data, size_t p_depth)
                {
                    if (0 == p_data.entities.size())
                    {
                        return;
                    }

                    std::string tab;
                    for (size_t i = 0; i < p_depth; i++) tab = tab + " ";

                    _MAGE_DEBUG(m_localLogger, tab + "depth = " + std::to_string(p_depth)

                        + " side_length = " + std::to_string(p_data.side_length)
                        //+ " local_position = " + std::to_string(p_data.local_position[0]) + " " + std::to_string(p_data.local_position[1])

                        + " xz min = " + std::to_string(p_data.xz_min[0]) + " " + std::to_string(p_data.xz_min[1])
                        + " xz max = " + std::to_string(p_data.xz_max[0]) + " " + std::to_string(p_data.xz_max[1]))
                        for (const auto& e : p_data.entities)
                        {
                            const auto& world_aspect{ e->aspectAccess(worldAspect::id) };

                            const auto& entity_worldposition_list{ world_aspect.getComponentsByType<transform::WorldPosition>() };
                            auto& entity_worldposition{ entity_worldposition_list.at(0)->getPurpose() };
                            const auto global_pos = *entity_worldposition.global_pos;


                            _MAGE_DEBUG(m_localLogger, "-> " + tab + e->getId() + " position = " + std::to_string(global_pos(3, 0)) + " " + std::to_string(global_pos(3, 2)));
                        }
                });
        }
        else // XtreeType::OCTREE
        {
            rgpd.second.octree_root->traverse([&](const SceneOctreeNode& p_data, size_t p_depth)
                {
                    if (0 == p_data.entities.size())
                    {
                        return;
                    }

                    std::string tab;
                    for (size_t i = 0; i < p_depth; i++) tab = tab + " ";

                    _MAGE_DEBUG(m_localLogger, tab + "depth = " + std::to_string(p_depth)

                        + " side_length = " + std::to_string(p_data.side_length)
                        + " local_position = " + std::to_string(p_data.local_position[0]) + " " + std::to_string(p_data.local_position[1]) + " " + std::to_string(p_data.local_position[2])

                        + " xz min = " + std::to_string(p_data.xyz_min[0]) + " " + std::to_string(p_data.xyz_min[1]) + " " + std::to_string(p_data.xyz_min[2])
                        + " xz max = " + std::to_string(p_data.xyz_max[0]) + " " + std::to_string(p_data.xyz_max[1]) + " " + std::to_string(p_data.xyz_max[2]))

                        for (const auto& e : p_data.entities)
                        {
                            const auto& world_aspect{ e->aspectAccess(worldAspect::id) };

                            const auto& entity_worldposition_list{ world_aspect.getComponentsByType<transform::WorldPosition>() };
                            auto& entity_worldposition{ entity_worldposition_list.at(0)->getPurpose() };
                            const auto global_pos = *entity_worldposition.global_pos;

                            _MAGE_DEBUG(m_localLogger, "-> " + tab + e->getId() + " position = " + std::to_string(global_pos(3, 0)) + " " + std::to_string(global_pos(3, 0)) + " " + std::to_string(global_pos(3, 2)));
                        }
                });
        }
    }
    _MAGE_DEBUG(m_localLogger, ">>>>>>>>>>>>>>> XTREE DUMP END <<<<<<<<<<<<<<<<<<<<<<<<")
}

void StreamerSystem::dumpXTreeEntities()
{
    _MAGE_DEBUG(m_localLogger, ">>>>>>>>>>>>>>> XTREE ENTITIES BEGIN <<<<<<<<<<<<<<<<<<<<<<<<")

    for (const auto& rgpd : m_rendergraphpart_data)
    {
        _MAGE_DEBUG(m_localLogger, "for ViewGroup " + rgpd.first)

        for (const auto& e : rgpd.second.entities_to_monitor)
        {
            const core::Entity* entity{ e.second.entity };
            const auto& world_aspect{ entity->aspectAccess(worldAspect::id) };

            const auto& entity_worldposition_list{ world_aspect.getComponentsByType<transform::WorldPosition>() };
            auto& entity_worldposition{ entity_worldposition_list.at(0)->getPurpose() };
            const auto global_pos = *entity_worldposition.global_pos;

            if (XtreeType::QUADTREE == m_configuration.xtree_type)
            {
                if (e.second.quadtree_node)
                {
                    const SceneQuadTreeNode data{ e.second.quadtree_node->getData() };

                    _MAGE_DEBUG(m_localLogger, e.first + " position = " + std::to_string(global_pos(3, 0)) + " " + std::to_string(global_pos(3, 2))
                        + " tree -> xz min = " + std::to_string(data.xz_min[0]) + " " + std::to_string(data.xz_min[1])
                        + " xz max = " + std::to_string(data.xz_max[0]) + " " + std::to_string(data.xz_max[1]) + " depth = "
                        + std::to_string(e.second.quadtree_node->getDepth()) + " side length = " + std::to_string(data.side_length))
                }
                else
                {
                    _MAGE_DEBUG(m_localLogger, e.first + " position = " + std::to_string(global_pos(3, 0)) + " " + std::to_string(global_pos(3, 2))
                        + " NO SceneQuadTreeNode !!!")
                }
            }
            else // XtreeType::OCTREE
            {
                if (e.second.octree_node)
                {
                    const SceneOctreeNode data{ e.second.octree_node->getData() };

                    _MAGE_DEBUG(m_localLogger, e.first + " position = " + std::to_string(global_pos(3, 0)) + " " + std::to_string(global_pos(3, 1)) + " " + std::to_string(global_pos(3, 2))
                        + " tree -> xyz min = " + std::to_string(data.xyz_min[0]) + " " + std::to_string(data.xyz_min[1]) + " " + std::to_string(data.xyz_min[2])
                        + " xyz max = " + std::to_string(data.xyz_max[0]) + " " + std::to_string(data.xyz_max[1]) + " " + std::to_string(data.xyz_max[2])
                        + " depth = " + std::to_string(e.second.octree_node->getDepth()) + " side length = " + std::to_string(data.side_length))
                }
                else
                {
                    _MAGE_DEBUG(m_localLogger, e.first + " position = " + std::to_string(global_pos(3, 0)) + " " + std::to_string(global_pos(3, 1)) + " " + std::to_string(global_pos(3, 2))
                        + " NO SceneOctreeNode !!!")
                }

            }
        }
    }

    _MAGE_DEBUG(m_localLogger, ">>>>>>>>>>>>>>> XTREE ENTITIES END <<<<<<<<<<<<<<<<<<<<<<<<")
}

std::string StreamerSystem::filter_arguments_stack(const std::string p_input, const std::unordered_map<std::string, std::string> p_file_args)
{
    if (p_file_args.find(p_input) == p_file_args.end())
    {
        return p_input;
    }
    else
    {
        return p_file_args.at(p_input);
    }
}

void StreamerSystem::parseCombiner(StreamerSystem::Combiners p_combiner, const std::string& p_jsonsource)
{
    json::Combiner combiner;

    JS::ParseContext parseContext(p_jsonsource);
    if (parseContext.parseTo(combiner) != JS::Error::NoError)
    {
        const auto errorStr{ parseContext.makeErrorString() };
        _EXCEPTION("Cannot parse combiner: " + errorStr);
    }

    m_combiners[p_combiner] = combiner;
}


std::string StreamerSystem::build_combiner(StreamerSystem::Combiners p_combiner, const std::string& p_namesuffix, const std::string& p_current_parent, int p_target_stage, 
                                            int p_target_width, int p_target_height,
                                            std::vector<std::pair<int, int>> p_textures_resolutions)
{ 
    std::vector<std::pair<size_t, Texture>> inputs;

    const std::unordered_map<std::string, mage::Texture::Format> texture_format_translation
    {
        { "TEXTURE_RGB", mage::Texture::Format::TEXTURE_RGB },
        { "TEXTURE_FLOAT", mage::Texture::Format::TEXTURE_FLOAT },
        { "TEXTURE_FLOAT32", mage::Texture::Format::TEXTURE_FLOAT32 },
        { "TEXTURE_FLOATVECTOR", mage::Texture::Format::TEXTURE_FLOATVECTOR },
        { "TEXTURE_FLOATVECTOR32", mage::Texture::Format::TEXTURE_FLOATVECTOR32 },
    };

    const auto combiner{ m_combiners.at(p_combiner) };

    for(int i = 0; i < combiner.inputs.size(); i++)
    {
        const auto& input{ combiner.inputs.at(i) };

        int p_w_width = p_textures_resolutions.at(i).first;
        int p_w_height = p_textures_resolutions.at(i).second;

        int final_w_width = (json::fillWithWindowDims == input.buffer_texture.width ? p_w_width : input.buffer_texture.width);
        int final_h_width = (json::fillWithWindowDims == input.buffer_texture.height ? p_w_height : input.buffer_texture.height);

        const auto input_channnel{ Texture(texture_format_translation.at(input.buffer_texture.format_descr), final_w_width, final_h_width) };
        inputs.push_back(std::make_pair(input.stage, input_channnel));
    }

    int final_v_width = (json::fillWithViewportDims == combiner.width ? p_target_width : combiner.width);
    int final_v_height = (json::fillWithViewportDims == combiner.height ? p_target_height : combiner.height);

    const std::string queue_name{ combiner.id + "_" + p_namesuffix + "_queue" };

    const std::string entity_queue_name{ combiner.id + "Target_queue_Entity" + p_namesuffix };
    const std::string entity_target_name{ combiner.id + "Target_quad_Entity" + p_namesuffix };
    const std::string entity_view_name{ combiner.id + "Target_view_Entity" + p_namesuffix };

    const int target_stage{ p_target_stage };

    mage::helpers::plugRenderingTarget(m_entitygraph,
        queue_name,
        final_v_width, final_v_height,
        p_current_parent,
        entity_queue_name,
        entity_target_name,
        entity_view_name,
        combiner.shaders.at(0).name,
        combiner.shaders.at(1).name,
        inputs,
        target_stage);

    Entity* quad_ent{ m_entitygraph.node(entity_target_name).data() };
    auto& rendering_aspect{ quad_ent->aspectAccess(core::renderingAspect::id) };

    rendering::DrawingControl& dc{ rendering_aspect.getComponent<mage::rendering::DrawingControl>("drawingControl")->getPurpose() };

    const auto& vshader{ combiner.shaders.at(0) };
    for (const auto& arg : vshader.args)
    {
        dc.vshaders_map.push_back(std::make_pair(arg.source, arg.destination));
    }

    const auto& pshader{ combiner.shaders.at(1) };
    for (const auto& arg : pshader.args)
    {
        dc.pshaders_map.push_back(std::make_pair(arg.source, arg.destination));
    }

	return entity_target_name;
}

std::string StreamerSystem::build_scene_channel(bool p_target_clear,
                                            const core::maths::RGBAColor& p_color,
                                            bool p_zbuffer_clear,
                                            const std::string& p_channel_type,
                                            const std::string& p_current_parent,
                                            const std::string& p_entity_name,
                                            int p_target_stage)
{
    rendering::Queue q(p_entity_name);
    q.setTargetClearColor(p_color);

    q.enableTargetClearing(p_target_clear);
    q.enableTargetDepthClearing(p_zbuffer_clear);
    q.setTargetStage(p_target_stage);

    mage::helpers::plugRenderingQueue(m_entitygraph, q, p_current_parent, p_entity_name);

    // register passe default configs
    const auto renderingHelper{ mage::helpers::RenderingChannels::getInstance() };
    renderingHelper->createDefaultChannelConfig(p_entity_name, p_channel_type);

    return p_entity_name;
}


void StreamerSystem::buildRendergraphPart(const RendergraphBlueprint& p_blueprint, const std::string& p_parentEntityId, int p_w_width, int p_w_height, float p_characteristics_v_width, float p_characteristics_v_height)
{
	std::string current_parent{ p_parentEntityId };

    if(p_blueprint.fog_enabled)
    {        
        // update current parent to connect to
        current_parent = build_combiner(Combiners::COMBINER_FOG, "_0", current_parent, rendering::TARGET_0, p_w_width, p_w_height, 
                                                                                                            { std::make_pair(p_w_width, p_w_height), 
                                                                                                              std::make_pair(p_w_width, p_w_height) });

        // create zdepth channel !
		build_scene_channel(true, { 0, 0, 0, 255 }, true, "zdepth", current_parent, "ZdepthChannelScene_Entity", rendering::TARGET_1);
    }

    if (p_blueprint.lit_enabled)
    {        
        current_parent = build_combiner(Combiners::COMBINER_MODULATE_2_RGB, "_0", current_parent, rendering::TARGET_0, p_w_width, p_w_height, 
                                                                                                                        { std::make_pair(p_w_width, p_w_height), 
                                                                                                                          std::make_pair(p_w_width, p_w_height) });


        const auto parent_2 = build_combiner(Combiners::COMBINER_CUMULATE_3_RGB, "_0", current_parent, rendering::TARGET_1, p_w_width, p_w_height, 
                                                { std::make_pair(p_w_width, p_w_height), 
                                                  std::make_pair(p_w_width, p_w_height), 
                                                  std::make_pair(p_w_width, p_w_height) });

        build_scene_channel(true, { 0, 0, 0, 255 }, true, "ambient_lit", parent_2, "AmbientLitChannelScene_Entity", rendering::TARGET_0);        
        build_scene_channel(true, { 0, 0, 0, 255 }, true, "emissive_lit", parent_2, "EmissiveLitChannelScene_Entity", rendering::TARGET_1);

        if(p_blueprint.shadows_enabled)
        {
            // compute orthogonal projection matrix for shadowmap camera
            m_orthogonal_projection.orthogonal(m_characteristics_v_width * p_blueprint.shadowsmap_config.size, m_characteristics_v_height * p_blueprint.shadowsmap_config.size, 1.0, 100000.00000000000);


			m_view_direction_base_position = p_blueprint.shadowsmap_config.view_direction_base_position;
			m_view_distance = p_blueprint.shadowsmap_config.view_distance;


            const auto parent_combiner_for_shadows( build_combiner(Combiners::COMBINER_SHADOWS, "_forshadows", parent_2, rendering::TARGET_2, p_w_width, p_w_height,
                                                                    { std::make_pair(p_w_width, p_w_height),
                                                                      std::make_pair(p_w_width, p_w_height) }) );
            
            build_scene_channel(true, { 0, 0, 0, 255 }, true, "directional_lit", parent_combiner_for_shadows, "DirectionalLitChannelScene_Entity", rendering::TARGET_0);

            const auto parent_3 = build_scene_channel(true, { 255, 255, 255, 255 }, true, "shadows", parent_combiner_for_shadows, "ShadowsChannelScene_Entity", rendering::TARGET_1);



            helpers::plugTargetTexture(m_entitygraph, parent_3, "ShadowMapTarget_Entity", std::make_pair(Texture::STAGE_0, Texture(Texture::Format::TEXTURE_FLOAT32, 
                                        p_blueprint.shadowsmap_config.output_resol, p_blueprint.shadowsmap_config.output_resol)));


            
            rendering::Queue shadowMapChannelRenderingQueue("ShadowMapChannelScene_Entity");
            

            shadowMapChannelRenderingQueue.setTargetClearColor({ 255, 255, 255, 255 });
                        
            shadowMapChannelRenderingQueue.enableTargetClearing(true);
            shadowMapChannelRenderingQueue.enableTargetDepthClearing(true);
            shadowMapChannelRenderingQueue.setTargetStage(Texture::STAGE_0);

            mage::helpers::plugRenderingQueue(m_entitygraph, shadowMapChannelRenderingQueue, "ShadowMapTarget_Entity", "ShadowMapChannelScene_Entity");
            

            // register passe default configs
            const auto renderingHelper{ mage::helpers::RenderingChannels::getInstance() };
            renderingHelper->createDefaultChannelConfig("ShadowMapChannelScene_Entity", "shadows_map");


            if("" == m_appWindowsEntityName)
            {
                _EXCEPTION("No app window entity name set !");
			}

            auto& lookatJointEntityNode{ m_entitygraph.add(m_entitygraph.node(m_appWindowsEntityName), "shadowmap_lookatJoint_Entity") };

            const auto lookatJointEntity{ lookatJointEntityNode.data() };

            auto& lookat_time_aspect{ lookatJointEntity->makeAspect(core::timeAspect::id) };
            auto& lookat_world_aspect{ lookatJointEntity->makeAspect(core::worldAspect::id) };
            auto& tags_aspect{ lookatJointEntity->makeAspect(core::tagsAspect::id) };

            tags_aspect.addComponent<core::tagsAspect::GraphDomain>("domain", core::tagsAspect::GraphDomain::SCENEGRAPH);

            lookat_world_aspect.addComponent<transform::WorldPosition>("lookat_output");

			//core::maths::Real3Vector localpos{ 0.0, 0.0, 0.0 };
            //lookat_world_aspect.addComponent<core::maths::Real3Vector>("lookat_localpos", localpos);
            lookat_world_aspect.addComponent<core::maths::Real3Vector>("lookat_localpos");


            //lookat_world_aspect.addComponent<core::maths::Real3Vector>("lookat_targetpos", m_view_direction_base_position);
            lookat_world_aspect.addComponent<core::maths::Real3Vector>("lookat_targetpos");

            lookat_world_aspect.addComponent<transform::Animator>("animator", transform::Animator(
                {
                    {"lookatJointAnim.output", "lookat_output"},
                    {"lookatJointAnim.localpos", "lookat_localpos"},
                    {"lookatJointAnim.targetpos", "lookat_targetpos"}

                },
                helpers::makeLookat3DPosJointAnimator())
                );

            helpers::plugCamera(m_entitygraph, m_orthogonal_projection, "shadowmap_lookatJoint_Entity", "shadowmap_camera_Entity");


            m_scene_entities_rg_parts["shadowmap_lookatJoint_Entity"].insert("ShadowMapChannelScene_Entity");
            m_scene_entities_rg_parts["shadowmap_camera_Entity"].insert("ShadowMapChannelScene_Entity");


			m_shadowmap_lookatJoint_Entity = lookatJointEntity;


            const char shadowmap_viewgroup_json[] = R"json(
					{
						"name": "shadowmap",
						"queue_entities":
						[
							"ShadowMapChannelScene_Entity"
						]
					}
					)json";

            buildViewgroup(shadowmap_viewgroup_json, m_renderingQueueSystemSlot, m_resourceSystemSlot);

            auto renderingQueueSystemInstance{ dynamic_cast<mage::RenderingQueueSystem*>(SystemEngine::getInstance()->getSystem(m_renderingQueueSystemSlot)) };
            renderingQueueSystemInstance->setViewGroupMainView("shadowmap", "shadowmap_camera_Entity");

			// set shadowmap main cam as secondary for main viewgroup
            renderingQueueSystemInstance->setViewGroupSecondaryView(m_viewgroup_name_for_shadows_rendering, "shadowmap_camera_Entity");

            m_view_target_parent_level = p_blueprint.shadowsmap_config.view_target_parent_level;

            m_shadows_rendered = true;
		}
        else
        { 
            build_scene_channel(true, { 0, 0, 0, 255 }, true, "directional_lit", parent_2, "DirectionalLitChannelScene_Entity", rendering::TARGET_2);
        }
    }

    // plug diffuse channel

	build_scene_channel(true, { 0, 0, 0, 255 }, true, "diffuse", current_parent, "DiffuseChannelScene_Entity", rendering::TARGET_0);
}


void StreamerSystem::updateLightDirection(const mage::core::maths::Real3Vector& p_light_vector)
{
    if(m_shadows_rendered)
    {
        /*
        auto light_cartesian{ p_light_vector };
        light_cartesian.normalize();
        light_cartesian.scale(m_view_distance);

        
        auto& lookat_world_aspect{ m_shadowmap_lookatJoint_Entity->aspectAccess(core::worldAspect::id) };
        core::maths::Real3Vector& lookat_localpos{ lookat_world_aspect.getComponent<core::maths::Real3Vector>("lookat_localpos")->getPurpose() };
        
        lookat_localpos[0] = -light_cartesian[0] + m_view_direction_base_position[0];
        lookat_localpos[1] = -light_cartesian[1] + m_view_direction_base_position[1];
        lookat_localpos[2] = -light_cartesian[2] + m_view_direction_base_position[2];
        */

		m_light_vector = p_light_vector;
	}
}


void StreamerSystem::setRenderingQueueSystemSlot(int p_renderingQueueSystemSlot)
{
    m_renderingQueueSystemSlot = p_renderingQueueSystemSlot;
}

void StreamerSystem::setResourceSystemSlot(int p_resourceSystemSlot)
{
    m_resourceSystemSlot = p_resourceSystemSlot;
}

void StreamerSystem::setViewgroupNameForShadowsRendering(const std::string& p_viewgroup_name)
{
	m_viewgroup_name_for_shadows_rendering = p_viewgroup_name;
}

void StreamerSystem::setCharacteristicsViewSize(float p_characteristics_v_width, float p_characteristics_v_height)
{
    m_characteristics_v_width = p_characteristics_v_width;
    m_characteristics_v_height = p_characteristics_v_height;
}

core::Entity* StreamerSystem::getSceneEntityById(const std::string& p_entity_id) const
{ 
    if(m_scene_entities.count(p_entity_id))
    {
        return m_scene_entities.at(p_entity_id);
    }
    else
    {
		return nullptr;
	}
}