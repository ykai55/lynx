# CHANGELOG

## 0.1.0
1. [Feature] Migrate node-lynx to the embedder windowless headless renderer with Clay software rendering support.

## 0.0.13
1. [Bugfix] Correct Lynx type declarations and error casting in node-lynx.

## 0.0.11
1. [Feature] Add onReceivedError callback.

## 0.0.10
1. [Feature] Support UpdateGlobalProps API.

## 0.0.9
1. [Bugfix] Load resources should call napi_threadsafe_func for thread safety.

## 0.0.7
1. Support invoke cdp from sdk, so we don't need to depend on debug-router-driver and transport in domain socket.
2. Support sendTouchEvent API.

## 0.0.6
1. Support native crash backtrace print.

## 0.0.5
1. LoadTemplate API support processor/templateData/readOnly/enableRecycleTemplateBundle optional parameters.
2. LynxEnv support setAppInfo.

## 0.0.1
@lynx-js/node-lynx init
