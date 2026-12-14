#!/usr/bin/env python3
"""@if jp SetBool・Triggerの双方向相互運用を検証する。
@else Verify bidirectional SetBool/Trigger interoperability. @endif"""
import os
import subprocess
import sys
import queue
import threading
import time
os.environ.setdefault("ROS_DOMAIN_ID", str(90 + os.getpid() % 30))
os.environ.setdefault("ROS_AUTOMATIC_DISCOVERY_RANGE", "LOCALHOST")
import rclpy
from rclpy.executors import SingleThreadedExecutor
from std_srvs.srv import SetBool, Trigger
from test_ros2_interop import read_lines, wait_line, stop


def handle_bool(request, response):
    """@if jp 真偽値とUTF-8メッセージを返す。 @else Return a boolean and UTF-8 message. @endif"""
    response.success = request.data
    response.message = "有効 enabled" if request.data else "無効 disabled"
    return response


def handle_trigger(request, response):
    """@if jp 空要求へ応答する。 @else Respond to an empty request. @endif"""
    response.success = True
    response.message = "実行 triggered"
    return response


def check(client, request, expected, message):
    """@if jp 独立ROSクライアントから結果を照合する。 @else Verify a result using an independent ROS client. @endif"""
    assert client.wait_for_service(timeout_sec=10)
    future = client.call_async(request)
    deadline = time.monotonic() + 10
    while not future.done() and time.monotonic() < deadline:
        time.sleep(0.01)
    assert future.done(), "response timeout"
    result = future.result()
    assert result.success == expected and result.message == message, repr(result)


def main():
    """@if jp 複数インターフェースを接続・切断し双方向で検証する。 @else Verify both directions and reconnect multiple interfaces. @endif"""
    executable, module = sys.argv[1:]
    root = f"/standard_interop_{os.getpid()}"
    rclpy.init()
    node = rclpy.create_node("independent_standard_services")
    node.create_service(SetBool, root + "/ros/set_bool", handle_bool)
    node.create_service(Trigger, root + "/ros/trigger", handle_trigger)
    executor = SingleThreadedExecutor()
    executor.add_node(node)
    worker = threading.Thread(target=executor.spin)
    worker.start()
    rtc = None
    try:
        subprocess.run([executable, module, "outbound", root + "/ros"], check=True, timeout=40)
        print("PASS RTC -> ROS: SetBool/Trigger, 3 reconnect cycles", flush=True)
        rtc = subprocess.Popen([executable, module, "inbound", root + "/rtc"],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, bufsize=1, start_new_session=True)
        lines = queue.Queue()
        reader = threading.Thread(target=read_lines, args=(rtc, lines), daemon=True)
        reader.start()
        boolean = node.create_client(SetBool, root + "/rtc/set_bool")
        trigger = node.create_client(Trigger, root + "/rtc/trigger")
        for cycle in range(3):
            wait_line(lines, "READY", rtc)
            check(boolean, SetBool.Request(data=False), False, "無効 disabled")
            check(boolean, SetBool.Request(data=True), True, "有効 enabled")
            check(trigger, Trigger.Request(), True, "実行 triggered")
            rtc.stdin.write("disconnect\n")
            rtc.stdin.flush()
            wait_line(lines, "DISCONNECTED", rtc)
        assert rtc.wait(timeout=10) == 0
        print("PASS ROS -> RTC: SetBool/Trigger, UTF-8, empty request, 3 reconnect cycles", flush=True)
    finally:
        stop(rtc)
        executor.shutdown()
        worker.join(timeout=5)
        node.destroy_node()
        rclpy.shutdown()


if __name__ == "__main__":
    main()
