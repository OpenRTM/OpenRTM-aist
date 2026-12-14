#!/usr/bin/env python3
"""@if jp データ通信中のROS 2サービス接続・切断を検証する。
@else Verify ROS service connections during continuous data-port traffic. @endif
"""
import json
import os
import queue
import signal
import subprocess
import sys
import threading
import time

os.environ.setdefault("ROS_DOMAIN_ID", str(80 + os.getpid() % 20))
os.environ.setdefault("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST")
import rclpy
from rclpy.executors import SingleThreadedExecutor
from rclpy.qos import QoSProfile, ReliabilityPolicy, DurabilityPolicy
from std_msgs.msg import Int32
from example_interfaces.srv import AddTwoInts


def main():
    """@if jp 実データポートとサービスを同時に動かして確認する。 @else Exercise real data ports and services concurrently. @endif"""
    executable, dds_module, ros_module, service_module = sys.argv[1:5]
    stem = f"openrtm_coexist_{os.getpid()}"
    rclpy.init()
    node = rclpy.create_node("independent_coexistence_peer")
    lock = threading.Lock()
    data = {"published": 0, "received": 0, "last": 0, "errors": 0,
            "last_time": None, "max_gap": 0.0, "monitor": False, "service_calls": 0}
    qos = QoSProfile(depth=100, reliability=ReliabilityPolicy.BEST_EFFORT,
                     durability=DurabilityPolicy.VOLATILE)
    publisher = node.create_publisher(Int32, "/" + stem + "/in", qos)

    def publish():
        """@if jp 連番をROSからInPortへ50Hzで送信する。 @else Publish sequence numbers to the InPort at 50 Hz. @endif"""
        with lock:
            data["published"] += 1
            value = data["published"]
        publisher.publish(Int32(data=value))

    def receive(message):
        """@if jp OutPortからの連番と受信間隔を検査する。 @else Check OutPort sequence ordering and receive gaps. @endif"""
        now = time.monotonic()
        with lock:
            if message.data <= data["last"]:
                data["errors"] += 1
            if data["monitor"] and data["last_time"] is not None:
                data["max_gap"] = max(data["max_gap"], now - data["last_time"])
            data["last"] = message.data
            data["last_time"] = now
            data["received"] += 1

    def add(request, response):
        """@if jp RTC側Consumerから届くROS要求に応答する。 @else Answer ROS requests sent by the RTC consumer. @endif"""
        with lock:
            data["service_calls"] += 1
        response.sum = request.a + request.b
        return response

    timer = node.create_timer(0.02, publish)
    subscription = node.create_subscription(Int32, "/" + stem + "/out", receive, qos)
    service = node.create_service(AddTwoInts, "/" + stem + "/ros_add", add)
    client = node.create_client(AddTwoInts, "/" + stem + "/rtc_add")
    executor = SingleThreadedExecutor()
    executor.add_node(node)
    spin = threading.Thread(target=executor.spin)
    spin.start()
    process = None
    lines = queue.Queue()
    phases = []

    def forward():
        """@if jp 同一プロセス試験の出力を収集する。 @else Collect output from the single-process test. @endif"""
        for line in process.stdout:
            print(line.rstrip(), flush=True)
            lines.put(line.strip())

    def wait_for(prefix):
        """@if jp 指定した制御応答を期限付きで待つ。 @else Wait for a control response with a deadline. @endif"""
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            try:
                line = lines.get(timeout=0.1)
            except queue.Empty:
                if process.poll() is not None:
                    raise RuntimeError(f"RTC process exited with {process.returncode}")
                continue
            if line.startswith(prefix):
                return line
        raise TimeoutError(f"RTC did not report {prefix}")

    def command(text, expected):
        """@if jp データ転送を止めずにRTCへ制御指示を送る。 @else Send a control command without pausing data traffic. @endif"""
        process.stdin.write(text + "\n")
        process.stdin.flush()
        return wait_for(expected)

    def stats(label):
        """@if jp RTC側OutPortとInPortの実転送件数を取得する。 @else Obtain actual OutPort and InPort transfer counts. @endif"""
        fields = command("stats " + label, "STATE " + label + " ").split()
        return dict(zip(["sent", "received", "last", "errors"], map(int, fields[2:])))

    def phase(label):
        """@if jp 接続状態ごとに双方向データ通信の継続を確認する。 @else Verify continued bidirectional data traffic in each connection state. @endif"""
        before = stats(label + "_begin")
        with lock:
            received_before = data["received"]
        time.sleep(0.5)
        after = stats(label + "_end")
        with lock:
            ros_received = data["received"] - received_before
            errors = data["errors"]
        rtc_received = after["received"] - before["received"]
        assert ros_received >= 10, (label, "OutPort to ROS stopped", ros_received)
        assert rtc_received >= 10, (label, "ROS to InPort stopped", rtc_received)
        assert after["errors"] == 0 and errors == 0, (label, "data ordering/read/write error")
        phases.append({"phase": label, "ros_received": ros_received, "rtc_received": rtc_received})
        print(f"PASS {label}: OutPort->ROS={ros_received}, ROS->InPort={rtc_received}", flush=True)

    try:
        process = subprocess.Popen([executable, dds_module, ros_module, service_module, stem],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, bufsize=1, start_new_session=True)
        reader = threading.Thread(target=forward, daemon=True)
        reader.start()
        wait_for("READY")
        deadline = time.monotonic() + 15
        while True:
            rtc = stats("warmup")
            with lock:
                ready = data["received"] >= 10 and rtc["received"] >= 10
            if ready:
                break
            assert time.monotonic() < deadline, "DDS data ports did not discover the ROS peer"
            time.sleep(0.2)
        with lock:
            data["monitor"] = True
        phase("baseline")
        for cycle in range(1, 11):
            command("connect", f"CONNECTED {cycle}")
            assert client.wait_for_service(timeout_sec=5), "RTC ROS service not advertised"
            future = client.call_async(AddTwoInts.Request(a=cycle, b=42))
            deadline = time.monotonic() + 5
            while not future.done() and time.monotonic() < deadline:
                time.sleep(0.005)
            assert future.done() and future.result().sum == cycle + 42, "ROS to RTC service failed"
            phase(f"connected_{cycle}")
            slow_future = None
            if cycle == 5:
                slow_future = client.call_async(AddTwoInts.Request(a=-1000000, b=17))
                wait_for("REQUEST_STARTED")
                before_drain = stats("drain_begin")
                time.sleep(0.2)
                during_drain = stats("drain_running")
                assert during_drain["received"] - before_drain["received"] >= 5, "DDS InPort stalled during a service request"
            command("disconnect", f"DISCONNECTED {cycle}")
            if slow_future is not None:
                deadline = time.monotonic() + 5
                while not slow_future.done() and time.monotonic() < deadline:
                    time.sleep(0.005)
                assert slow_future.done() and slow_future.result().sum == -999983, "disconnect lost the in-flight service response"
                print("PASS DDS data continues and disconnect drains the in-flight service request", flush=True)
            deadline = time.monotonic() + 5
            while client.service_is_ready() and time.monotonic() < deadline:
                time.sleep(0.02)
            assert not client.service_is_ready(), "RTC ROS service still advertised after disconnect"
            phase(f"disconnected_{cycle}")
        final = stats("verified")
        with lock:
            result = dict(data)
        assert result["service_calls"] == 10, "not all RTC to ROS calls reached the independent server"
        assert result["max_gap"] < 1.0, ("data stream interrupted", result["max_gap"])
        command("quit", "PASS data ports and services coexist in one process")
        returncode = process.wait(timeout=15)
        assert returncode == 0, f"RTC shutdown failed: returncode={returncode}"
        reader.join(timeout=2)
        print("RESULT " + json.dumps({"cycles": 10, "shared_dds_participant": True, "rtc": final, "ros": result, "phases": phases}), flush=True)
    finally:
        if process is not None and process.poll() is None:
            os.killpg(process.pid, signal.SIGTERM)
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait(timeout=5)
        executor.shutdown(timeout_sec=5)
        spin.join(timeout=5)
        node.destroy_node()
        rclpy.shutdown()


if __name__ == "__main__":
    main()
