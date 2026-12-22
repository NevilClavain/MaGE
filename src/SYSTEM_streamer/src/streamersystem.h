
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

#pragma once

#include <vector>
#include <queue>
#include <unordered_set>
#include <unordered_map>
#include <string>
#include <memory>
#include <algorithm>
#include <random>
#include <limits>
#include <cmath>


#include <json_struct/json_struct.h>

#include "eventsource.h"

#include "sysengine.h"
#include "resourcesystem.h"

#include "linemeshe.h"

#include "system.h"
#include "matrix.h"
#include "tvector.h"

#include "syncvariable.h"

#include "matrixfactory.h"
#include "xtree.h"

#include "logsink.h"
#include "logconf.h"
#include "logging.h"


namespace mage
{
    //fwd decl
    namespace core { class Entity; }
    namespace core { class Entitygraph; }
    namespace core { class ComponentContainer; }

    enum class StreamerSystemEvent
    {
    };

    namespace json
    {
        // JSON struct for rendergraph part

        static constexpr int fillWithWindowDims{ -1 };
        static constexpr int fillWithViewportDims{ -1 };

        struct BufferTexture
        {
            std::string format_descr; // ex : "TEXTURE_RGB" for Texture::Format::TEXTURE_RGB, "TEXTURE_FLOAT32" for Texture(Texture::Format::TEXTURE_FLOAT32
            int         width{ fillWithWindowDims };
            int         height{ fillWithWindowDims };

            JS_OBJ(format_descr, width, height);
        };

        struct StagedBufferTexture
        {
            int             stage{ 0 };
            BufferTexture   buffer_texture;

            JS_OBJ(stage, buffer_texture);
        };

        struct ShaderArg
        {
            std::string source;
            std::string destination;

            JS_OBJ(source, destination);
        };

        struct ShaderWithArgs
        {
            std::string             name;
            std::vector<ShaderArg>  args;

            JS_OBJ(name, args);
        };

        struct RGBA8
        {
            int r;
            int g;
            int b;
            int a;

            JS_OBJ(r, g, b, a);
        };

        // fwd decl
        struct RendergraphNode;


        // NEW !
        struct Combiner
        {
            std::string                         id;
            int                                 width{ fillWithViewportDims };
            int                                 height{ fillWithViewportDims };
            std::vector<ShaderWithArgs>         shaders;
            std::vector<StagedBufferTexture>    inputs;

            JS_OBJ(id, width, height, shaders, inputs);
        };

        struct Target
        {
            std::string                         descr;

            int                                 width{ fillWithViewportDims };
            int                                 height{ fillWithViewportDims };

            std::vector<ShaderWithArgs>         shaders;

            std::vector<StagedBufferTexture>    inputs;
            int                                 target_stage{ -1 };

            std::vector<RendergraphNode>        subs_nodes;

            JS_OBJ(descr, width, height, shaders, inputs, target_stage, subs_nodes);
        };

        struct Queue
        {
            std::string                         id;

            std::string                         rendering_channel_type;

            bool                                target_clear;
            RGBA8                               target_clear_color;            
            bool                                target_depth_clear;
            int                                 target_stage{ -1 };

            JS_OBJ(id, rendering_channel_type, target_clear, target_clear_color, target_depth_clear, target_stage);
        };

        struct RendergraphNode
        {
            Target target;
            Queue  queue;

            JS_OBJ(target, queue);
        };

        struct RendergraphNodesCollection
        {
            std::vector<RendergraphNode>     subs_nodes;

            JS_OBJ(subs_nodes);
        };

        ///////////////////////////////////////////////////////////////////

        struct ViewGroup
        {
            std::string name;

            std::vector<std::string> queue_entities;

            JS_OBJ(name, queue_entities);
        };

        ///////////////////////////////////////////////////////////////////

        // JSON struct for scenegraph part

        struct SyncVariable
        {
            std::string type;
            double      step;
            std::string direction;
            double      initial_value;
            double      min;
            double      max;
            std::string management;
            std::string initial_state;

            JS_OBJ(type, step, direction, initial_value, min, max, management, initial_state);         
        };

        struct ValueGenerator
        {
            std::string         type;  // "increment", "rand"

            double              increment_init_value;
            double              increment_step;

            int                 rand_seed;
            double              rand_interval_min;
            std::string         rand_distribution_type;
            std::vector<double> rand_distribution_arguments;

            JS_OBJ(type, increment_init_value, increment_step, rand_seed, rand_interval_min, rand_distribution_type, rand_distribution_arguments);
        };


        struct ScalarDirectValueMatrixSource
        {
            std::string         descr;
            double              value;

            JS_OBJ(descr, value);
        };

        struct Vector3DirectValueMatrixSource
        {
            std::string         descr;
            double              x;
            double              y;
            double              z;

            JS_OBJ(descr, x, y, z);
        };

        struct Vector4DirectValueMatrixSource
        {
            std::string         descr;

            double              x;
            double              y;
            double              z;
            double              w;

            JS_OBJ(descr, x, y, z, w);
        };


        struct ValueGeneratorSource
        {
            std::string         descr;
            ValueGenerator      value_generator;

            JS_OBJ(descr, value_generator);
        };

        struct SyncVarValueMatrixSource
        {
            std::string         descr;
            SyncVariable        sync_var;

            JS_OBJ(descr, sync_var);
        };

        struct ScalarDatacloudValueMatrixSource
        {
            std::string         descr;
            std::string         var_name;

            JS_OBJ(descr, var_name);
        };

        struct Vector3DatacloudValueMatrixSource
        {   
            std::string         descr;
            std::string         var_name;

            JS_OBJ(descr, var_name);
        };

        struct Vector4DatacloudValueMatrixSource
        {            
            std::string         descr;
            std::string         var_name;

            JS_OBJ(descr, var_name);
        };

        struct MatrixFactory
        {
            std::string                         type; //"translation", "rotation", "scaling"

            SyncVarValueMatrixSource            x_syncvar_value;
            SyncVarValueMatrixSource            y_syncvar_value;
            SyncVarValueMatrixSource            z_syncvar_value;
            SyncVarValueMatrixSource            w_syncvar_value;

            Vector4DatacloudValueMatrixSource   xyzw_datacloud_value;
            Vector3DatacloudValueMatrixSource   xyz_datacloud_value;
            ScalarDatacloudValueMatrixSource    x_datacloud_value;
            ScalarDatacloudValueMatrixSource    y_datacloud_value;
            ScalarDatacloudValueMatrixSource    z_datacloud_value;
            ScalarDatacloudValueMatrixSource    w_datacloud_value;

            Vector4DirectValueMatrixSource      xyzw_direct_value;
            Vector3DirectValueMatrixSource      xyz_direct_value;

            ScalarDirectValueMatrixSource       x_direct_value;
            ScalarDirectValueMatrixSource       y_direct_value;
            ScalarDirectValueMatrixSource       z_direct_value;
            ScalarDirectValueMatrixSource       w_direct_value;

            ValueGeneratorSource                x_generated_value;
            ValueGeneratorSource                y_generated_value;
            ValueGeneratorSource                z_generated_value;
            ValueGeneratorSource                w_generated_value;


            JS_OBJ(type, x_syncvar_value, y_syncvar_value, z_syncvar_value, w_syncvar_value,
                         x_generated_value, y_generated_value, z_generated_value, w_generated_value,
                         xyzw_datacloud_value, xyz_datacloud_value, x_datacloud_value, y_datacloud_value, z_datacloud_value, w_datacloud_value,
                         xyzw_direct_value, xyz_direct_value, x_direct_value, y_direct_value, z_direct_value, w_direct_value);
        };

        struct Real3Vector
        {
            double x;
            double y;
            double z;

            JS_OBJ(x, y, z);
        };

        struct Animator
        {            
            std::string                 descr;

            std::string                 helper;
            std::vector<std::string>    helper_strings_args; // if animator needs string arguments
            std::vector<Real3Vector>    helper_realvector3_args; // if animator needs Real3Vector arguments

            std::vector<MatrixFactory>  matrix_factory_chain;
            
            JS_OBJ(descr, helper, matrix_factory_chain, helper_strings_args, helper_realvector3_args);
        };

        struct WorldAspect
        {            
            // world aspect can have only 1 animator
            Animator animator;
            JS_OBJ(animator);
        };

        struct Meshe
        {            
            std::string                         descr;
            std::string                         filename;
            std::string                         meshe_id;

            JS_OBJ(descr, filename, meshe_id);
        };

        struct TextureFile
        {
            int             stage{ -1 };
            std::string     filename;

            JS_OBJ(stage, filename);
        };

        struct RenderState
        {
            std::string operation;
            std::string argument;

            JS_OBJ(operation, argument);
        };

        struct ChannelConfig
        {           
            std::string	                rendering_channel_type;
            std::vector<RenderState>	rs_list;

            int	                        rendering_order{ -1 };

            std::vector<TextureFile>    textures_files_list;

            std::string                 vshader;
            std::string                 pshader;

            JS_OBJ(rendering_channel_type, rs_list, rendering_order, textures_files_list, vshader, pshader);
        };

        struct ShaderParam
        {          
            std::string datacloud_name;
            std::string param_name;

            JS_OBJ(datacloud_name, param_name);
        };

        struct PassShadersParams
        {           
            std::string	                rendering_channel_type;
            std::vector<ShaderParam>    shaders_params;

            JS_OBJ(rendering_channel_type, shaders_params);
        };

        struct Channels
        {           
            std::vector<ChannelConfig>      configs;

            std::vector<PassShadersParams>  vertex_shaders_params;
            std::vector<PassShadersParams>  pixel_shaders_params;

            JS_OBJ(configs, vertex_shaders_params, pixel_shaders_params);
        };

        struct ResourceAspect
        {            
            Meshe meshe;

            JS_OBJ(meshe);
        };

        struct ScenegraphEntity
        {            
            std::string                     id;
            WorldAspect                     world_aspect;
            ResourceAspect                  resource_aspect;
            std::string                     helper;
            Channels                        channels;

            std::vector<ScenegraphEntity>   subs;
            
            JS_OBJ(id, world_aspect, resource_aspect, helper, channels, subs);
        };

        struct ScenegraphEntitiesCollection
        {            
            std::vector<ScenegraphEntity>               subs;

            JS_OBJ(subs);
        };

        ///////////////////////////////////

        struct FileStringArgument
        {
            std::string                                 key;
            std::string                                 value;

            JS_OBJ(key, value);
        };


        struct AnimatorRepeat
        {
            int                                         number;
            Animator                                    animator;

            JS_OBJ(number, animator);
        };

        struct InstancesFactory
        {                        
            std::vector<Animator>                       animators;
            std::vector<AnimatorRepeat>                 animator_repeat;

            JS_OBJ(animators, animator_repeat);
        };

        struct ScenegraphNode
        {
            std::string                                 file;

            std::vector<FileStringArgument>             file_string_args;

            std::vector<Real3Vector>                    file_realvector3_args;

            double                                      meshe_size{ 1.0 };

            std::vector<std::string>                    tags;

            std::vector<std::string>                    rendergraph_parts;

            InstancesFactory                            instances_factory;
            
            JS_OBJ(file, file_string_args, file_realvector3_args, meshe_size, tags, rendergraph_parts, instances_factory);
        };

        struct Scenegraph
        {
            std::vector<ScenegraphNode> entities;
            JS_OBJ(entities);
        };

    } // json


    struct ShadowsMapConfig
    {
        mage::core::maths::Real3Vector  view_direction_base_position;
        double                          view_distance;
        int							    view_target_parent_level;
		int                             output_resol;
        double						    size;
    };

    struct RendergraphBlueprint
    {
		bool                lit_enabled{ false };
        bool                fog_enabled{ false };
        bool                shadows_enabled{ false };

		ShadowsMapConfig    shadowsmap_config;
    };


    class IValueGenerator
    {
    public:
        virtual double generateValue() = 0;
    };

    class IncrementalValueGenerator : public IValueGenerator
    {
    public:

        IncrementalValueGenerator() = delete;

        IncrementalValueGenerator(double p_initial_value, double p_increment):
        m_value(p_initial_value),
        m_increment(p_increment)
        {
        }

        double generateValue() override
        {
            const double value = m_value;
            m_value += m_increment;
            return value;
        }

    private:

        double m_increment{ 0 };
        double m_value{ 0 };

    };

    class RandomValueGenerator : public IValueGenerator
    {
    public:

        RandomValueGenerator() = delete;

        RandomValueGenerator(int p_seed, double p_interval_min, const std::string& p_distribution_type, const std::vector<double>& p_distribution_arguments)
            : m_seed(p_seed)
            , m_interval_min(p_interval_min)
            , m_distribution_type(p_distribution_type)
            , m_distribution_arguments(p_distribution_arguments)
            , m_generator(p_seed)
        {
            if (m_distribution_type == "uniform") 
            {
                const double a = m_distribution_arguments.size() > 0 ? m_distribution_arguments[0] : 0.0;
                const double b = m_distribution_arguments.size() > 1 ? m_distribution_arguments[1] : 1.0;
                m_uniform = std::uniform_real_distribution<double>(a, b);
            }
            else if (m_distribution_type == "normal") 
            {
                const double mean = m_distribution_arguments.size() > 0 ? m_distribution_arguments[0] : 0.0;
                const double stddev = m_distribution_arguments.size() > 1 ? m_distribution_arguments[1] : 1.0;
                m_normal = std::normal_distribution<double>(mean, stddev);
            }
            else if (m_distribution_type == "exponential") 
            {
                const double lambda = m_distribution_arguments.size() > 0 ? m_distribution_arguments[0] : 1.0;
                m_exponential = std::exponential_distribution<double>(lambda);
            }
            else if (m_distribution_type == "poisson") 
            {
                const double mean = m_distribution_arguments.size() > 0 ? m_distribution_arguments[0] : 1.0;
                m_poisson = std::poisson_distribution<int>(mean);
            }
        }

        double generateValue() override
        {
            double value = 0.0;
            bool valid = false;
            constexpr int max_attempts = 10000;

            for (int attempt = 0; attempt < max_attempts; ++attempt)
            {
                if (m_distribution_type == "uniform") 
                {
                    value = m_uniform(m_generator);
                }
                else if (m_distribution_type == "normal") 
                {
                    value = m_normal(m_generator);
                }
                else if (m_distribution_type == "exponential") 
                {
                    value = m_exponential(m_generator);
                }
                else if (m_distribution_type == "poisson") 
                {
                    value = static_cast<double>(m_poisson(m_generator));
                }
                else 
                {
                    value = std::uniform_real_distribution<double>(0.0, 1.0)(m_generator);
                }

                // Vérifie la distance minimale avec toutes les valeurs déjà générées
                valid = std::all_of(
                    m_generated_values.begin(),
                    m_generated_values.end(),
                    [&](double v) { return std::abs(value - v) >= m_interval_min; }
                );

                if (valid) 
                {
                    m_generated_values.push_back(value);
                    return value;
                }
            }

            // Si on ne trouve pas de valeur valide, on retourne la dernière générée ou 0
            if (!m_generated_values.empty())
                return m_generated_values.back();
            return 0.0;
        }


    private:
        double                                      m_seed;
        double                                      m_interval_min;
        std::string                                 m_distribution_type;
        std::vector<double>                         m_distribution_arguments;

        std::default_random_engine                  m_generator;
        std::uniform_real_distribution<double>      m_uniform;
        std::normal_distribution<double>            m_normal;
        std::exponential_distribution<double>       m_exponential;
        std::poisson_distribution<int>              m_poisson;

        std::vector<double>                         m_generated_values;
    };

    class EntityRendering
    {
    public:
        EntityRendering() = default;
        
        EntityRendering(const json::Channels& p_channels) :
            m_channels(p_channels)
        {
        }

        bool isRendered() const
        {
            return m_rendered;
        }

    private:
        json::Channels      m_channels;
        bool                m_request_rendering         { false };
        bool                m_rendered                  { false }; // if true, passes are actually mapped in rendergraph side and so entity is normally rendered

        static constexpr int m_rendering_state_ttl_max{ 20 };  // in number of frames

        int                 m_rendering_state_current_ttl{ 0 };

        friend class StreamerSystem;
    };
   
    class StreamerSystem : public mage::core::System, public mage::property::EventSource<StreamerSystemEvent, const std::string&>
    {
    private:

        // node for quadtree
        struct SceneQuadTreeNode
        {
            double                                              side_length{ 0 };
            core::maths::Real2Vector                            local_position;

            core::maths::Real2Vector                            xz_min;
            core::maths::Real2Vector                            xz_max;

            std::unordered_set<mage::core::Entity*>             entities;
        };

        // node for Octree
        struct SceneOctreeNode
        {
            double                                              side_length{ 0 };
            core::maths::Real3Vector                            local_position;

            core::maths::Real3Vector                            xyz_min;
            core::maths::Real3Vector                            xyz_max;

            std::unordered_set<mage::core::Entity*>             entities;
        };

        struct XTreeEntity
        {
            core::Entity*                                       entity{ nullptr };

            //ptr vers le node correspondant dans le xtree 
            core::QuadTreeNode<SceneQuadTreeNode>*              quadtree_node{ nullptr }; 
            core::OctreeNode<SceneOctreeNode>*                  octree_node{ nullptr };

			bool												static_object{ false };
        };


        // regroup main infos related to a rendergraph part:
        // 
        //  > associated viewgroup
        //  > xtree stuff

        struct RendergraphPartData
        {
            json::ViewGroup                                                                         viewgroup;

            std::unique_ptr<core::QuadTreeNode<SceneQuadTreeNode>>                                  quadtree_root;
            std::unique_ptr<core::OctreeNode<SceneOctreeNode>>                                      octree_root;

            // regrouping here all entities dispatched in m_xtree_root above
            std::unordered_map<std::string, XTreeEntity>                                            entities_to_monitor;
        };

        /////////////////////////////////////////////////////////////////////////////////
        // place cam in appropriate xtree leaf : utility lambda

        const std::function<void(core::QuadTreeNode<SceneQuadTreeNode>*, const core::maths::Matrix&, core::Entity*, StreamerSystem::XTreeEntity&)> m_place_cam_on_quadtree_leaf
        {
            [&](core::QuadTreeNode<SceneQuadTreeNode>* p_current_node, const core::maths::Matrix& p_global_pos, core::Entity* p_entity, StreamerSystem::XTreeEntity& p_xtreeEntity)
            {
                if (p_current_node->isLeaf())
                {
                    // REMOVE from previous location
                    if (p_xtreeEntity.quadtree_node)
                    {
                        p_xtreeEntity.quadtree_node->dataAccess().entities.erase(p_entity);
                    }

                    p_current_node->dataAccess().entities.insert(p_entity);
                    p_xtreeEntity.quadtree_node = p_current_node;
                }
                else
                {
                    for (int i = 0; i < core::QuadTreeNode<SceneQuadTreeNode>::ChildCount; i++)
                    {
                        auto child { p_current_node->getChild(i) };

                        if (StreamerSystem::is_inside_quadtreenode(child->getData(), p_global_pos))
                        {
                            m_place_cam_on_quadtree_leaf(child, p_global_pos, p_entity, p_xtreeEntity);
                        }
                    }
                }
            }
        };

        const std::function<void(core::OctreeNode<SceneOctreeNode>*, const core::maths::Matrix&, core::Entity*, StreamerSystem::XTreeEntity&)> m_place_cam_on_octree_leaf
        {
            [&](core::OctreeNode<SceneOctreeNode>* p_current_node, const core::maths::Matrix& p_global_pos, core::Entity* p_entity, StreamerSystem::XTreeEntity& p_xtreeEntity)
            {
                if (p_current_node->isLeaf())
                {
                    // REMOVE from previous location
                    if (p_xtreeEntity.octree_node)
                    {
                        p_xtreeEntity.octree_node->dataAccess().entities.erase(p_entity);
                    }

                    p_current_node->dataAccess().entities.insert(p_entity);
                    p_xtreeEntity.octree_node = p_current_node;
                }
                else
                {
                    for (int i = 0; i < core::OctreeNode<SceneOctreeNode>::ChildCount; i++)
                    {
                        auto child { p_current_node->getChild(i) };

                        if (StreamerSystem::is_inside_octreenode(child->getData(), p_global_pos))
                        {
                            m_place_cam_on_octree_leaf(child, p_global_pos, p_entity, p_xtreeEntity);
                        }
                    }
                }
            }
        };


        /////////////////////////////////////////////////////////////////////////////////
        // place 3D object in appropriate xtree leaf : utility lambda

        const std::function<void(core::QuadTreeNode<SceneQuadTreeNode>*, double, const core::maths::Matrix&, core::Entity*, StreamerSystem::XTreeEntity&)> m_place_obj_on_quadtree_leaf
        {
            [&](core::QuadTreeNode<SceneQuadTreeNode>* p_current_node, double p_obj_size, const core::maths::Matrix& p_global_pos, core::Entity* p_entity, StreamerSystem::XTreeEntity& p_xtreeEntity)
            {
                if (p_current_node->isLeaf())
                {
                    // leaf reached, cannt go beyond, so place it anyway

                    // REMOVE from previous location
                    if (p_xtreeEntity.quadtree_node)
                    {
                        p_xtreeEntity.quadtree_node->dataAccess().entities.erase(p_entity);
                    }

                    p_current_node->dataAccess().entities.insert(p_entity);
                    p_xtreeEntity.quadtree_node = p_current_node;
                }
                else
                {
                    if (StreamerSystem::is_inside_quadtreenode(p_current_node->getData(), p_global_pos))
                    {
                        const double node_size{ p_current_node->getData().side_length };

                        const auto ratio{ p_obj_size / node_size };

                        // m_configuration.object_xtreenode_ratio the higher, the deepest in the tree the object will be stored (object will be stored in xtree node with dims close to object size)
                        // m_configuration.object_xtreenode_ratio the lower, the highest in the tree the object will be stored (object will be stored in xtree node with dims really big compared to object size)

                        if (ratio > m_configuration.object_xtreenode_ratio)
                        {
                            //place it
                            
                            // REMOVE from previous location
                            if (p_xtreeEntity.quadtree_node)
                            {
                                p_xtreeEntity.quadtree_node->dataAccess().entities.erase(p_entity);
                            }

                            p_current_node->dataAccess().entities.insert(p_entity);
                            p_xtreeEntity.quadtree_node = p_current_node;
                        }
                        else
                        {
                            for (int i = 0; i < core::QuadTreeNode<SceneQuadTreeNode>::ChildCount; i++)
                            {
                                auto child{ p_current_node->getChild(i) };
                                m_place_obj_on_quadtree_leaf(child, p_obj_size, p_global_pos, p_entity, p_xtreeEntity);
                            }
                        }
                    }
                }
            }
        };

        const std::function<void(core::OctreeNode<SceneOctreeNode>*, double, const core::maths::Matrix&, core::Entity*, StreamerSystem::XTreeEntity&)> m_place_obj_on_octree_leaf
        {
            [&](core::OctreeNode<SceneOctreeNode>* p_current_node, double p_obj_size, const core::maths::Matrix& p_global_pos, core::Entity* p_entity, StreamerSystem::XTreeEntity& p_xtreeEntity)
            {
                if (p_current_node->isLeaf())
                {
                    // leaf reached, cannt go beyond, so place it anyway

                    // REMOVE from previous location
                    if (p_xtreeEntity.octree_node)
                    {
                        p_xtreeEntity.octree_node->dataAccess().entities.erase(p_entity);
                    }

                    p_current_node->dataAccess().entities.insert(p_entity);
                    p_xtreeEntity.octree_node = p_current_node;
                }
                else
                {
                    if (StreamerSystem::is_inside_octreenode(p_current_node->getData(), p_global_pos))
                    {
                        const double node_size{ p_current_node->getData().side_length };

                        const auto ratio{ p_obj_size / node_size };
                        if (ratio > m_configuration.object_xtreenode_ratio)
                        {
                            //place it

                            // REMOVE from previous location
                            if (p_xtreeEntity.octree_node)
                            {
                                p_xtreeEntity.octree_node->dataAccess().entities.erase(p_entity);
                            }

                            p_current_node->dataAccess().entities.insert(p_entity);
                            p_xtreeEntity.octree_node = p_current_node;
                        }
                        else
                        {
                            for (int i = 0; i < core::OctreeNode<SceneOctreeNode>::ChildCount; i++)
                            {
                                auto child{ p_current_node->getChild(i) };
                                m_place_obj_on_octree_leaf(child, p_obj_size, p_global_pos, p_entity, p_xtreeEntity);
                            }
                        }
                    }
                }
            }
        };

    public:

        enum class XtreeType
        {
            QUADTREE,
            OCTREE
        };

        enum class Combiners
        {
            COMBINER_CUMULATE_2_RGB,
            COMBINER_CUMULATE_3_RGB,
            COMBINER_MODULATE_2_RGB,
            COMBINER_FOG,
            COMBINER_SHADOWS,
        };


        struct Configuration
        {
            Configuration()
            {
                center[0] = 0.0;
                center[1] = 0.0;
                center[2] = 0.0;
            }

            double                      scene_size                  { 5000 };
            int                         xtree_max_depth             { 6 };
            int                         max_neighbourood_depth      { 2 };
            double                      object_xtreenode_ratio      { 0.1 };            
            XtreeType                   xtree_type                  { XtreeType::QUADTREE };
            core::maths::Real3Vector    center;
        };

        StreamerSystem() = delete;
        StreamerSystem(core::Entitygraph& p_entitygraph);
        ~StreamerSystem() = default;

        void run();

        void configure(const Configuration& p_config);

		void parseCombiner(Combiners p_combiner, const std::string& p_jsonsource);
        

		core::Entity* getSceneEntityById(const std::string& p_entity_id) const;


		void buildRendergraphPart(const RendergraphBlueprint& p_blueprint, const std::string& p_parentEntityId, int p_w_width, int p_w_height, float p_characteristics_v_width, float p_characteristics_v_height);


        void buildScenegraphPart(const std::string& p_jsonsource, const std::string& p_parentEntityId, const mage::core::maths::Matrix p_perspective_projection);

		void registerEntity(core::Entity* p_entity);


        void buildViewgroup(const std::string& p_jsonsource, int p_renderingQueueSystemSlot, int p_resourceSystemSlot);

        void requestEntityRendering(const std::string& p_entity_id, bool p_render_it);


        void dumpXTree();
        void dumpXTreeEntities();

        void enableSystem(bool p_enabled);

        bool isEnabled() const;

        void setAppWindowsEntityName(const std::string& p_entityName);


        void updateLightDirection(const mage::core::maths::Real3Vector& p_light_vector);



        void setRenderingQueueSystemSlot(int p_renderingQueueSystemSlot);
        void setResourceSystemSlot(int p_resourceSystemSlot);

		void setViewgroupNameForShadowsRendering(const std::string& p_viewgroup_name);

		void setCharacteristicsViewSize(float p_characteristics_v_width, float p_characteristics_v_height);

    private:


        static bool is_inside_quadtreenode(const SceneQuadTreeNode& p_qtn, const core::maths::Matrix& p_global_pos);
        static bool is_inside_octreenode(const SceneOctreeNode& p_otn, const core::maths::Matrix& p_global_pos);

        void register_to_queues(const json::Channels& p_channels, mage::core::Entity* p_entity);

        void unregister_from_queues(mage::core::Entity* p_entity);

        void init_XTree(RendergraphPartData& p_rgpd);

        template<typename SceneXTreeNode, typename XTreeType>
        void update_XTree(XTreeType* p_xtree_root,
                            std::unordered_map<std::string,
                            XTreeEntity>& p_xtree_entities,
                            const std::function<void(XTreeType*, const core::maths::Matrix&, core::Entity*, StreamerSystem::XTreeEntity&)>& p_place_cam_on_leaf_func,
                            const std::function<void(XTreeType*, double, const core::maths::Matrix&, core::Entity*, StreamerSystem::XTreeEntity&)>& p_place_obj_on_leaf_func,
                            const std::function<bool(const StreamerSystem::XTreeEntity&)> p_hasnode_func,
                            const std::function<bool(StreamerSystem::XTreeEntity&, const core::maths::Matrix&)> p_is_inside_func);

        template<typename SceneXTreeNode, typename XTreeType>
        void check_XTree(const std::string& p_viewgroup_name,
                            const std::unordered_map<std::string, StreamerSystem::XTreeEntity>& p_xtree_entities,
                            const json::ViewGroup& p_viewgroup,
                            const std::function<XTreeType* (const StreamerSystem::XTreeEntity&)>& p_get_node_func);


        bool compute_entity(core::Entity* p_entity, const core::ComponentContainer& p_world_components);

        std::string build_combiner(Combiners p_combiner, const std::string& p_namesuffix, 
                                    const std::string& p_current_parent, int p_target_stage, 
			                        int p_target_width, int p_target_height,
                                    std::vector<std::pair<int, int>> p_textures_resolutions);

        std::string build_scene_channel(bool p_target_clear, const core::maths::RGBAColor& p_color,
                                    bool p_zbuffer_clear, 
                                    const std::string& p_channel_type, 
                                    const std::string& p_current_parent, 
                                    const std::string& p_entity_name,
                                    int p_target_stage);

        void build_scenegraph_entity(const std::string& p_jsonsource,
            const std::vector<std::string>& p_rendergraph_parts,
            const json::Animator& p_animator,
            const std::vector<std::string>& p_tags,
            double p_meshe_size,
            const std::string& p_parentEntityId,
            const mage::core::maths::Matrix p_perspective_projection,
            const std::unordered_map<std::string, std::string> p_file_args,
            const std::vector<json::Real3Vector>& p_file_realvector3_args,
            const std::unordered_map<std::string, std::unique_ptr<IValueGenerator>>& p_generators);



        bool                                                                                    m_enabled{ false };

        bool                                                                                    m_xtree_check_enabled{ true };

        mutable mage::core::logger::Sink                                                        m_localLogger;


        ///////////////////////////// TABLES
        std::unordered_map<std::string, mage::core::Entity*>                                    m_scene_entities;

        std::unordered_map<std::string, std::unordered_map<std::string, mage::core::Entity*>>   m_rendering_proxies; // i.e rendering_entites ;-)

        std::unordered_map<std::string, std::unordered_set<std::string>>                        m_scene_entities_rg_parts; // rendergraph parts for each scene entity (defined in json as "rendergraph_parts" array)

        std::unordered_map<std::string, EntityRendering>                                        m_entity_renderings;        // entities rendering infos (channels, etc...)

		std::unordered_map<std::string, RendergraphPartData>                                    m_rendergraphpart_data;     // indexed by viewgroup id : "view" of each xtrees + entities to monitor + viewgroup infos (including viewgroup related queues


        // for each viewgroup (id)
        // list of Entities to render regarding viewgroup camera current pos
        std::unordered_map<std::string, 
			std::unordered_set<mage::core::Entity*>>                                            m_found_entities_to_render;   // entities actually rendered foreach viewgroup (id) regarding viewgroup camera current pos
			                    

        std::unordered_map<std::string, double>                                                 m_objects_sizes;   // key = entity id


        /////////////////////////////////
      
        Configuration                                                                           m_configuration;
        bool                                                                                    m_configured{ false };


        int                                                                                     m_renderingQueueSystemSlot{ -1 };
        int                                                                                     m_resourceSystemSlot{ -1 };


        /////////////////////////////////

        std::queue<core::Entity*>                                                               m_newly_added_entities;

        /////////////////////////////////


		std::unordered_map<Combiners, json::Combiner>                                           m_combiners;

        std::string                                                                             m_appWindowsEntityName;

        //////////////////////////////////////////////////////////////////////////////////////////////////////////////
        //////////////////////////////////////////////////////////////////////////////////////////////////////////////
        // for shadows rendering

        mage::core::maths::Real3Vector                                                          m_light_vector;

        mage::core::maths::Matrix                                                               m_orthogonal_projection;
        mage::core::maths::Real3Vector                                                          m_view_direction_base_position; // for quadtree mode only :(
        double                                                                                  m_view_distance;


        core::Entity*                                                                           m_shadowmap_lookatJoint_Entity { nullptr };

        bool                                                                                    m_shadows_rendered{ false };


		std::unordered_map<std::string, core::QuadTreeNode<SceneQuadTreeNode>*>                 m_current_quadtree_leaves; // indexed by viewgroup id
        std::unordered_map<std::string, core::OctreeNode<SceneOctreeNode>*>                     m_current_octree_leaves; // indexed by viewgroup id


		std::string																			    m_viewgroup_name_for_shadows_rendering{ "" };

        float                                                                                   m_characteristics_v_width;
        float                                                                                   m_characteristics_v_height;

		int																					    m_view_target_parent_level{ 0 };

        //////////////////////////////////////////////////////////////////////////////////////////////////////////////
        //////////////////////////////////////////////////////////////////////////////////////////////////////////////

        
        void register_scene_entity(mage::core::Entity* p_entity);

        core::SyncVariable build_syncvariable_fromjson(const json::SyncVariable& p_syncvar);

        mage::transform::MatrixFactory process_matrixfactory_fromjson(const json::MatrixFactory& p_json_matrix_factory, 
                                                                        mage::core::ComponentContainer& p_world_aspect, 
                                                                        mage::core::ComponentContainer& p_time_aspect, 
                                                                        const std::unordered_map<std::string, std::unique_ptr<IValueGenerator>>& p_generators);

        void init_values_generator_from_matrix_factory(const std::vector<json::MatrixFactory>& p_mfs_chain, std::unordered_map<std::string, std::unique_ptr<IValueGenerator>>& p_generators);

        std::string filter_arguments_stack(const std::string p_input, const std::unordered_map<std::string, std::string> p_file_args);
    };


    /////////////////////////////////////////////////////////////////////////////////
    /////////////////////////////////////////////////////////////////////////////////
    /////////////////////////////////////////////////////////////////////////////////
    /////////////////////////////////////////////////////////////////////////////////

    template<typename SceneXTreeNode, typename XTreeType>
    void StreamerSystem::update_XTree(XTreeType* p_xtree_root, 
                                                std::unordered_map<std::string, StreamerSystem::XTreeEntity>& p_xtree_entities,
                                                const std::function<void(XTreeType*, const core::maths::Matrix&, core::Entity*, StreamerSystem::XTreeEntity&)>& p_place_cam_on_leaf_func,
                                                const std::function<void(XTreeType*, double, const core::maths::Matrix&, core::Entity*, StreamerSystem::XTreeEntity&)>& p_place_obj_on_leaf_func,
                                                const std::function<bool(const StreamerSystem::XTreeEntity&)> p_hasnode_func,
                                                const std::function<bool(StreamerSystem::XTreeEntity&, const core::maths::Matrix&)> p_is_inside_func)
    {
		
        std::vector<StreamerSystem::XTreeEntity > entities_to_remove;

        for (auto& xe : p_xtree_entities)
        {
            core::Entity* entity{ xe.second.entity };

            const auto& world_aspect{ entity->aspectAccess(worldAspect::id) };

            const auto& entity_worldposition_list{ world_aspect.getComponentsByType<transform::WorldPosition>() };
            auto& entity_worldposition{ entity_worldposition_list.at(0)->getPurpose() };
            const auto global_pos = *entity_worldposition.global_pos;            

            ///////////////////////////////////////////////

            if (!p_hasnode_func(xe.second))
            {
                //// PLACE NEW

                if (entity->hasAspect(cameraAspect::id))
                {
                    // camera

                    p_place_cam_on_leaf_func(p_xtree_root, global_pos, entity, xe.second);
                }
                else if (entity->hasAspect(resourcesAspect::id))
                {
                    const double meshe_size{ m_objects_sizes.at(entity->getId()) };

                    const auto& resources_aspect{ entity->aspectAccess(resourcesAspect::id) };

                    const auto meshes_list{ resources_aspect.getComponentsByType<std::pair<std::pair<std::string, std::string>, TriangleMeshe>>() };
                    if (meshes_list.size() > 0)
                    {
                        auto& meshe_descr{ meshes_list.at(0)->getPurpose() };
                        TriangleMeshe& meshe{ meshe_descr.second };

                        if (TriangleMeshe::State::RENDERERLOADED == meshe.getState())
                        {                                                        
                            p_place_obj_on_leaf_func(p_xtree_root, meshe_size, global_pos, entity, xe.second);                            
                        }
                    }
                    else
                    {
                        const auto lines_meshes_list{ resources_aspect.getComponentsByType<std::pair<std::pair<std::string, std::string>, LineMeshe>>() };

                        if (lines_meshes_list.size() > 0)
                        {
                            auto& meshe_descr{ lines_meshes_list.at(0)->getPurpose() };
                            LineMeshe& meshe{ meshe_descr.second };

                            if (LineMeshe::State::RENDERERLOADED == meshe.getState())
                            {
                                p_place_obj_on_leaf_func(p_xtree_root, meshe_size, global_pos, entity, xe.second);
                            }
                        }

                    }
                }
            }
            else
            {
                if (entity_worldposition.globalpos_is_valid && xe.second.static_object)
                {
                    entities_to_remove.push_back(xe.second); // correctly placed at final location and static, so dont need to monitor this one : remove from p_xtree_entities list
                }

                //// UPDATE

                if (entity->hasAspect(cameraAspect::id))
                {
                    const bool is_inside{ p_is_inside_func(xe.second, global_pos) };
                    if (!is_inside)
                    {
                        // update location in xtree
                        p_place_cam_on_leaf_func(p_xtree_root, global_pos, entity, xe.second);
                    }
                }
                else if (entity->hasAspect(resourcesAspect::id) /* && !xe.second.is_static */)
                {
                    const bool is_inside{ p_is_inside_func(xe.second, global_pos) };

                    if (!is_inside)
                    {
                        // update location in xtree
                        const auto& resources_aspect{ entity->aspectAccess(resourcesAspect::id) };

                        const auto meshes_list{ resources_aspect.getComponentsByType<std::pair<std::pair<std::string, std::string>, TriangleMeshe>>() };
                        if (meshes_list.size() > 0)
                        {
                            auto& meshe_descr{ meshes_list.at(0)->getPurpose() };
                            TriangleMeshe& meshe{ meshe_descr.second };

                            if (TriangleMeshe::State::BLOBLOADED == meshe.getState())
                            {
                                const double meshe_size{ meshe.getSize() };
                                p_place_obj_on_leaf_func(p_xtree_root, meshe_size, global_pos, entity, xe.second);
                            }
                        }
                    }
                }
            }
        }

        for(auto e : entities_to_remove)
        {
            p_xtree_entities.erase(e.entity->getId());
		}
    }


    template<typename SceneXTreeNode, typename XTreeType>
    void StreamerSystem::check_XTree(const std::string& p_viewgroup_name, 
                                        const std::unordered_map<std::string, StreamerSystem::XTreeEntity>& p_xtree_entities, 
                                            const json::ViewGroup& p_viewgroup, 
                                            const std::function<XTreeType* (const StreamerSystem::XTreeEntity&)>& p_get_node_func)
    {
        // for current view group, find current camera id 

        auto renderingQueueSystemInstance{ dynamic_cast<mage::RenderingQueueSystem*>(SystemEngine::getInstance()->getSystem(m_renderingQueueSystemSlot)) };
        const auto current_views{ renderingQueueSystemInstance->getViewGroupCurrentViews(p_viewgroup.name) };

        const std::string main_camera_id{ current_views.first };

        if (main_camera_id != "" && p_xtree_entities.count(main_camera_id))
        {
            XTreeEntity camera_xe{ p_xtree_entities.at(main_camera_id) };
            // XTree node where camera is actualy locat
            XTreeType* node_containing_camera{ p_get_node_func(camera_xe) }; // get xe.quadtree or xe.octree regarding XTreeType used :)

            const std::function<void(std::unordered_set<mage::core::Entity*>&, XTreeType*, int)> search_near_entities
            {
                [&](std::unordered_set<mage::core::Entity*>& p_found_entities, XTreeType* p_node, int p_neighbourood_depth)
                {
                    if (p_neighbourood_depth > m_configuration.max_neighbourood_depth)
                    {
                        return;
                    }

                    ////////// search in current node
                    const SceneXTreeNode& scene_xtree_node{ p_node->getData() };
                    for (mage::core::Entity* e : scene_xtree_node.entities)
                    {
                        if (m_entity_renderings.count(e->getId()) > 0)
                        {
                            // store only those than can be rendered
                            p_found_entities.insert(e);
                        }
                    }

                    ////////// search in current node neighbours

                    std::vector<XTreeType*> neighbours{ p_node->getNeighbours() };
                    for (XTreeType* n : neighbours)
                    {
                        if (nullptr != n)
                        {
                            search_near_entities(p_found_entities, n, p_neighbourood_depth + 1);
                        }
                    }
                }
            };


            std::unordered_set<mage::core::Entity*> found_entities; // search entities in camera's neighbourood

            if (node_containing_camera)
            {
                while (1)
                {
                    search_near_entities(found_entities, node_containing_camera, 0);

                    node_containing_camera = node_containing_camera->getParent();
                    if (nullptr == node_containing_camera)
                    {
                        break;
                    }
                }

                // new entities discovered, to render
                for (mage::core::Entity* entity : found_entities)
                {
                    m_found_entities_to_render[p_viewgroup.name].insert(entity);

                    // just discovered -> ask for rendering
                    if (!m_entity_renderings.at(entity->getId()).m_rendered)
                    {
                        _MAGE_DEBUG(m_localLogger, "Now discovered = " + entity->getId() + " -> START_rendering");
                        m_entity_renderings.at(entity->getId()).m_request_rendering = true;
                    }
                }

                if (m_found_entities_to_render.count(p_viewgroup.name))
                {
                    std::vector<mage::core::Entity*> to_remove;

                    for (mage::core::Entity* rendered_entity : m_found_entities_to_render.at(p_viewgroup.name))
                    {
                        if (!found_entities.count(rendered_entity))
                        {
                            // not found no more -> ask to stop rendering
                            if (m_entity_renderings.at(rendered_entity->getId()).m_rendered)
                            {
                                _MAGE_DEBUG(m_localLogger, "Not found no more in neigbourood: " + rendered_entity->getId() + " -> STOP_rendering");

                                m_entity_renderings.at(rendered_entity->getId()).m_request_rendering = false;
                            }

                            // and remove from m_found_entities_to_render
                            to_remove.push_back(rendered_entity);
                        }
                    }
                    for (mage::core::Entity* entity : to_remove)
                    {
                        m_found_entities_to_render.at(p_viewgroup.name).erase(entity);
                    }
                }
            }
        }
    };
}
