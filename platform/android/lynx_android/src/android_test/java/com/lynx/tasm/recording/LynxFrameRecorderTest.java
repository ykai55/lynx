// Copyright 2026 The Lynx Authors. All rights reserved.
// Licensed under the Apache License Version 2.0 that can be found in the
// LICENSE file in the root directory of this source tree.

package com.lynx.tasm.recording;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertTrue;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import org.json.JSONArray;
import org.json.JSONObject;
import org.junit.Test;

public class LynxFrameRecorderTest {
  private static final AtomicInteger sInstanceIds = new AtomicInteger(900000);

  @Test
  public void pendingUIOperationsBeforeInitialTreeAreIgnored() throws Exception {
    int instanceId = sInstanceIds.incrementAndGet();
    LynxFrameRecorder recorder = LynxFrameRecorder.inst();
    CountDownLatch frameLatch = new CountDownLatch(2);
    List<JSONObject> frames = Collections.synchronizedList(new ArrayList<>());
    recorder.setFrameCallback(instanceId, frame -> {
      frames.add(frame);
      frameLatch.countDown();
    });

    try {
      recorder.startRecording(instanceId);
      recorder.recordCreateNode(instanceId, 1, "old-view", null, null);
      recorder.recordInitialTree(instanceId, new int[] {2}, new String[] {"view"},
          new Object[] {null}, new Object[] {null}, new int[] {-1}, new int[] {-1}, new float[25],
          new boolean[] {false}, new boolean[] {false}, null);
      recorder.recordUpdateLayout(
          instanceId, 3, 0, 0, 10, 10, new float[4], new float[4], new float[4], null, null, 0);
      recorder.stopRecording(instanceId);

      assertTrue(frameLatch.await(5, TimeUnit.SECONDS));
      assertFalse(containsOperationSign(frames, 1));
      assertTrue(containsOperationSign(frames, 2));
      assertTrue(containsOperationSign(frames, 3));
    } finally {
      recorder.clearFrameCallback(instanceId);
      recorder.clearFrames(instanceId);
    }
  }

  @Test
  public void initialTreeRecordsTextExtraData() throws Exception {
    int instanceId = sInstanceIds.incrementAndGet();
    LynxFrameRecorder recorder = LynxFrameRecorder.inst();
    CountDownLatch frameLatch = new CountDownLatch(1);
    List<JSONObject> frames = Collections.synchronizedList(new ArrayList<>());
    recorder.setFrameCallback(instanceId, frame -> {
      frames.add(frame);
      frameLatch.countDown();
    });

    try {
      recorder.startRecording(instanceId);
      recorder.recordInitialTree(instanceId, new int[] {7}, new String[] {"text"},
          new Object[] {null}, new Object[] {null}, new int[] {-1}, new int[] {-1}, new float[25],
          new boolean[] {false}, new boolean[] {false}, new String[] {"hello"});

      assertTrue(frameLatch.await(5, TimeUnit.SECONDS));
      JSONObject payload =
          findOperationPayload(frames, LynxFrameRecorder.EVENT_LYNX_UI_UPDATE_EXTRA_DATA, 7);
      assertEquals("text", payload.getString("type"));
      assertEquals("hello", payload.getString("text"));
    } finally {
      recorder.stopRecording(instanceId);
      recorder.clearFrameCallback(instanceId);
      recorder.clearFrames(instanceId);
    }
  }

  @Test
  public void uiOperationPayloadOmitsUnusedFields() throws Exception {
    int instanceId = sInstanceIds.incrementAndGet();
    LynxFrameRecorder recorder = LynxFrameRecorder.inst();
    CountDownLatch frameLatch = new CountDownLatch(2);
    List<JSONObject> frames = Collections.synchronizedList(new ArrayList<>());
    recorder.setFrameCallback(instanceId, frame -> {
      frames.add(frame);
      frameLatch.countDown();
    });

    try {
      recorder.startRecording(instanceId);
      recorder.recordInitialTree(instanceId, new int[] {8}, new String[] {"view"},
          new Object[] {null}, new Object[] {null}, new int[] {-1}, new int[] {-1}, new float[25],
          new boolean[] {false}, new boolean[] {false}, null);
      recorder.recordInvoke(instanceId, 8, "noop", null);
      recorder.stopRecording(instanceId);

      assertTrue(frameLatch.await(5, TimeUnit.SECONDS));
      JSONObject createPayload =
          findOperationPayload(frames, LynxFrameRecorder.EVENT_LYNX_UI_CREATE_NODE, 8);
      assertFalse(createPayload.has("isFlatten"));
      assertFalse(createPayload.has("nodeIndex"));

      JSONObject layoutPayload =
          findOperationPayload(frames, LynxFrameRecorder.EVENT_LYNX_UI_UPDATE_LAYOUT, 8);
      assertFalse(layoutPayload.has("nodeIndex"));

      JSONObject updatePropsPayload =
          findOperationPayload(frames, LynxFrameRecorder.EVENT_LYNX_UI_UPDATE_PROPS, 8);
      assertFalse(updatePropsPayload.has("tendToFlatten"));

      JSONObject invokePayload =
          findOperationPayload(frames, LynxFrameRecorder.EVENT_LYNX_UI_INVOKE, 8);
      assertFalse(invokePayload.has("context"));
      assertFalse(invokePayload.has("callback"));
    } finally {
      recorder.clearFrameCallback(instanceId);
      recorder.clearFrames(instanceId);
    }
  }

  private static boolean containsOperationSign(List<JSONObject> frames, int sign) throws Exception {
    synchronized (frames) {
      for (JSONObject frame : frames) {
        JSONObject event = frame.getJSONObject("event");
        JSONObject data = event.optJSONObject("data");
        if (data == null) {
          continue;
        }
        JSONArray operations = data.optJSONArray("operations");
        if (operations == null) {
          continue;
        }
        for (int operationIndex = 0; operationIndex < operations.length(); ++operationIndex) {
          JSONObject payload = operations.getJSONObject(operationIndex).optJSONObject("data");
          if (payload != null && payload.optInt("sign", Integer.MIN_VALUE) == sign) {
            return true;
          }
        }
      }
    }
    return false;
  }

  private static JSONObject findOperationPayload(List<JSONObject> frames, int eventType, int sign)
      throws Exception {
    synchronized (frames) {
      for (JSONObject frame : frames) {
        JSONObject event = frame.getJSONObject("event");
        JSONObject data = event.optJSONObject("data");
        if (data == null) {
          continue;
        }
        JSONArray operations = data.optJSONArray("operations");
        if (operations == null) {
          continue;
        }
        for (int operationIndex = 0; operationIndex < operations.length(); ++operationIndex) {
          JSONObject operation = operations.getJSONObject(operationIndex);
          if (operation.optInt("eventType", Integer.MIN_VALUE) != eventType) {
            continue;
          }
          JSONObject payload = operation.optJSONObject("data");
          if (payload != null && payload.optInt("sign", Integer.MIN_VALUE) == sign) {
            return payload;
          }
        }
      }
    }
    throw new AssertionError("operation not found, eventType=" + eventType + ", sign=" + sign);
  }
}
