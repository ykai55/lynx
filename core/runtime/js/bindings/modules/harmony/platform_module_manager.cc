// Copyright 2024 The Lynx Authors. All rights reserved.
// Licensed under the Apache License Version 2.0 that can be found in the
// LICENSE file in the root directory of this source tree.

#include "core/runtime/js/bindings/modules/harmony/platform_module_manager.h"

#include <utility>

#include "base/include/fml/message_loop.h"
#include "base/include/log/logging.h"
#include "base/include/platform/harmony/napi_util.h"
#include "base/threading/task_runner_manufactor.h"

namespace lynx {
namespace harmony {
namespace {

void LogEnsureSendableFailed() { LOGE("EnsureSendable failed"); }

}  // namespace

PlatformModuleManager::PlatformModuleManager(napi_env env,
                                             napi_value module_args[5],
                                             napi_value sendable_module_args[5])
    : env_(env) {
  napi_create_reference(env, module_args[0], 0, &js_module_manager_);
  napi_create_reference(env, module_args[1], 0, &js_get_module_);
  AddPlatformModules(module_args[2], module_args[3], module_args[4], false);
  napi_value undefined;
  napi_get_undefined(env, &undefined);
  napi_serialize(env_, sendable_module_args[0], undefined, undefined,
                 &sendable_js_module_manager_buffer_);
  napi_serialize(env_, sendable_module_args[1], undefined, undefined,
                 &sendable_js_module_buffer_);
  AddPlatformModules(sendable_module_args[2], sendable_module_args[3],
                     sendable_module_args[4], true);
}

PlatformModuleManager::~PlatformModuleManager() {
  LOGI("~PlatformModuleManager");
  napi_env sendable_js_module_manager_env = nullptr;
  napi_ref sendable_js_module_manager = nullptr;
  fml::RefPtr<fml::TaskRunner> sendable_js_module_manager_runner;
  napi_env sendable_js_get_module_env = nullptr;
  napi_ref sendable_js_get_module = nullptr;
  fml::RefPtr<fml::TaskRunner> sendable_js_get_module_runner;
  void* sendable_js_module_manager_buffer = nullptr;
  void* sendable_js_module_buffer = nullptr;
  {
    std::lock_guard<std::mutex> lock(sendable_mutex_);
    sendable_js_module_manager_env =
        std::exchange(sendable_js_module_manager_env_, nullptr);
    sendable_js_module_manager =
        std::exchange(sendable_js_module_manager_, nullptr);
    sendable_js_module_manager_runner =
        std::exchange(sendable_js_module_manager_runner_, nullptr);
    sendable_js_get_module_env =
        std::exchange(sendable_js_get_module_env_, nullptr);
    sendable_js_get_module = std::exchange(sendable_js_get_module_, nullptr);
    sendable_js_get_module_runner =
        std::exchange(sendable_js_get_module_runner_, nullptr);
    sendable_js_module_manager_buffer =
        std::exchange(sendable_js_module_manager_buffer_, nullptr);
    sendable_js_module_buffer =
        std::exchange(sendable_js_module_buffer_, nullptr);
  }
  auto delete_ref = [](napi_env env, napi_ref ref,
                       fml::RefPtr<fml::TaskRunner> runner) {
    if (!ref || !env) {
      return;
    }
    auto task = [env, ref]() { napi_delete_reference(env, ref); };
    if (runner) {
      fml::TaskRunner::RunNowOrPostTask(runner, std::move(task));
    } else {
      task();
    }
  };
  delete_ref(sendable_js_module_manager_env, sendable_js_module_manager,
             sendable_js_module_manager_runner);
  delete_ref(sendable_js_get_module_env, sendable_js_get_module,
             sendable_js_get_module_runner);
  fml::TaskRunner::RunNowOrPostTask(
      base::UIThread::GetRunner(),
      [env = env_, js_module_manager = js_module_manager_,
       js_get_module = js_get_module_,
       sendable_js_module_manager_buffer = sendable_js_module_manager_buffer,
       sendable_js_module_buffer = sendable_js_module_buffer]() {
        napi_delete_reference(env, js_module_manager);
        napi_delete_reference(env, js_get_module);
        if (sendable_js_module_manager_buffer) {
          napi_delete_serialization_data(env,
                                         sendable_js_module_manager_buffer);
        }
        if (sendable_js_module_buffer) {
          napi_delete_serialization_data(env, sendable_js_module_buffer);
        }
      });
}

napi_value PlatformModuleManager::JSModuleManager(napi_env env, bool sendable) {
  napi_value result = nullptr;
  if (sendable) {
    result = EnsureSendable(
        env, sendable_js_module_manager_buffer_, sendable_js_module_manager_,
        sendable_js_module_manager_env_, sendable_js_module_manager_runner_,
        sendable_js_module_manager_initializing_, sendable_mutex_,
        sendable_cv_);
  } else {
    napi_get_reference_value(env, js_module_manager_, &result);
  }
  return result;
}

napi_value PlatformModuleManager::JSGetModuleFunc(napi_env env, bool sendable) {
  napi_value result = nullptr;
  if (sendable) {
    result = EnsureSendable(
        env, sendable_js_module_buffer_, sendable_js_get_module_,
        sendable_js_get_module_env_, sendable_js_get_module_runner_,
        sendable_js_get_module_initializing_, sendable_mutex_, sendable_cv_);
  } else {
    napi_get_reference_value(env, js_get_module_, &result);
  }
  return result;
}

void PlatformModuleManager::AddPlatformModules(napi_value module_key,
                                               napi_value module_value,
                                               napi_value sync_methods_value,
                                               bool sendable) {
  DCHECK(base::NapiUtil::IsArray(env_, module_key));
  DCHECK(base::NapiUtil::IsArray(env_, module_value));
  DCHECK(base::NapiUtil::IsArray(env_, sync_methods_value));
  uint32_t length;
  napi_get_array_length(env_, module_key, &length);
  for (uint32_t i = 0; i < length; i++) {
    napi_value module;
    napi_get_element(env_, module_key, i, &module);
    napi_value methods;
    napi_get_element(env_, module_value, i, &methods);
    napi_value sync_methods;
    napi_get_element(env_, sync_methods_value, i, &sync_methods);
    DCHECK(base::NapiUtil::IsArray(env_, methods));

    std::string key = base::NapiUtil::ConvertToShortString(env_, module);
    std::vector<std::string> method_names;
    base::NapiUtil::ConvertToArrayString(env_, methods, method_names);

    auto& info = js_module_map_[key];
    info.sendable = sendable;
    info.methods = std::move(method_names);
    info.sync_methods.clear();
    if (base::NapiUtil::IsArray(env_, sync_methods)) {
      std::vector<std::string> sync_method_names;
      base::NapiUtil::ConvertToArrayString(env_, sync_methods,
                                           sync_method_names);
      info.sync_methods.insert(sync_method_names.begin(),
                               sync_method_names.end());
    }
  }
}

napi_value PlatformModuleManager::EnsureSendable(
    napi_env env, void*& buffer, napi_ref& ref, napi_env& ref_env,
    fml::RefPtr<fml::TaskRunner>& ref_task_runner, bool& initializing,
    std::mutex& mutex, std::condition_variable& cv) {
  napi_value result = nullptr;
  if (env == nullptr) {
    LogEnsureSendableFailed();
    return nullptr;
  }

  napi_ref local_ref = nullptr;
  void* local_buffer = nullptr;
  bool should_initialize = false;
  // A PlatformModuleManager is scoped to one renderer ArkTS context. The
  // sendable path lazily materializes one napi_ref per serialized handle and
  // rejects cross-env reuse instead of sharing a napi_ref across napi_envs.
  {
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait(lock, [&ref, &initializing]() { return ref || !initializing; });
    if (ref) {
      if (ref_env != env) {
        LogEnsureSendableFailed();
        return nullptr;
      }
      local_ref = ref;
    } else {
      if (!buffer) {
        LogEnsureSendableFailed();
        return nullptr;
      }
      local_buffer = std::exchange(buffer, nullptr);
      initializing = true;
      should_initialize = true;
    }
  }

  auto restore_buffer_after_failure = [&]() {
    {
      std::lock_guard<std::mutex> lock(mutex);
      if (!ref && !buffer) {
        buffer = local_buffer;
        local_buffer = nullptr;
      }
      initializing = false;
    }
    cv.notify_all();
  };

  if (should_initialize) {
    napi_value value = nullptr;
    napi_status status = napi_deserialize(env, local_buffer, &value);
    if (status != napi_ok) {
      LogEnsureSendableFailed();
      restore_buffer_after_failure();
      return nullptr;
    }
    napi_ref new_ref = nullptr;
    status = napi_create_reference(env, value, 0, &new_ref);
    if (status != napi_ok) {
      LogEnsureSendableFailed();
      restore_buffer_after_failure();
      return nullptr;
    }
    fml::RefPtr<fml::TaskRunner> new_task_runner;
    if (auto* message_loop =
            fml::MessageLoop::IsInitializedForCurrentThread()) {
      new_task_runner = message_loop->GetTaskRunner();
    } else {
      LogEnsureSendableFailed();
      status = napi_delete_reference(env, new_ref);
      if (status != napi_ok) {
        LogEnsureSendableFailed();
      }
      restore_buffer_after_failure();
      return nullptr;
    }
    {
      std::lock_guard<std::mutex> lock(mutex);
      ref = new_ref;
      ref_env = env;
      ref_task_runner = std::move(new_task_runner);
      local_ref = ref;
      initializing = false;
    }
    cv.notify_all();
    status = napi_delete_serialization_data(env, local_buffer);
    if (status != napi_ok) {
      LogEnsureSendableFailed();
    }
    local_buffer = nullptr;
  }

  if (local_ref == nullptr) {
    LogEnsureSendableFailed();
    return nullptr;
  }
  napi_status status = napi_get_reference_value(env, local_ref, &result);
  if (status != napi_ok) {
    LogEnsureSendableFailed();
    return nullptr;
  }
  return result;
}

}  // namespace harmony
}  // namespace lynx
