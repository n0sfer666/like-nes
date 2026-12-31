#pragma once

#include <webgpu/webgpu.h>

#include <cstdint>

#include "pass_format.hpp"

namespace mat::detail {

// Сборка пайплайна вынесена из кэша: у кэша вопрос «какой пайплайн у этого материала», здесь —
// «как он устроен». Раскладка вершинных атрибутов и состояния смешивания больше нигде не нужны, а
// вместе с поиском по ключу они дают файл, в котором две ответственности.
WGPUBlendState blend_state(uint8_t blend);
WGPUShaderModule make_module(WGPUDevice device, const char* wgsl);

// Группа 0 — та же, что у обычных квадов (`render::make_quad_layout`), поэтому текстура квада
// привязывается один раз и для материала, и без него; группа 1 — вспомогательная текстура эффекта.
// Раскладка живёт РЯДОМ со сборкой пайплайна, потому что её обязан взять и валидатор бейка.
WGPUBindGroupLayout make_aux_layout(WGPUDevice device);
WGPUPipelineLayout make_effect_layout(WGPUDevice device, WGPUBindGroupLayout aux);

// Буфер 0 — `render::Quad`, буфер 1 — `render::QuadParams`, оба по инстансам; один цветовой таргет,
// смешивание по `blend`.
// Возвращает nullptr, если валидатор отказал, — решение о запасном принимает кэш.
WGPURenderPipeline make_pipeline(WGPUDevice device, WGPUPipelineLayout layout,
                                 WGPUShaderModule module, const char* entry, uint8_t blend,
                                 const render::PassFormat& target);

// Запасной модуль: рисует ровный маркерный цвет и собирается всегда. ASCII-строка в коде, а не
// файл на диске: запасной путь, которому нужен читаемый файл, отказывает ровно тогда, когда он
// единственный, кто ещё работает.
const char* fallback_wgsl();

} // namespace mat::detail
