/*!
 * @file CaoBackend.h
 * @if jp
 * @brief CAO Automationバックエンドの生成インターフェース
 * @else
 * @brief Creation interface for the CAO Automation backend.
 * @endif
 */
#pragma once
#include "CobottaSession.h"
#ifdef _WIN32
struct IDispatch;
namespace OrinArm {
/*!
 * @if jp
 * @brief 呼び出し元が用意したCAO Automation参照を使うバックエンドを作る
 * @else
 * @brief Create a backend using a caller-supplied CAO Automation reference.
 * @endif
 * @details
 * @if jp
 * 参照を複製して保持する。open/closeと呼び出しは参照を利用できる同じCOMスレッドで行う。
 * 通常の接続は引数なしのmakeCaoBackendを使う。テストではIDispatchの代替実装を渡せる。
 * @else
 * Retain a duplicated reference. Open, close and invoke on the same compatible COM thread.
 * Normal connections use makeCaoBackend without arguments. Tests may supply an IDispatch double.
 * @endif
 */
std::unique_ptr<Backend> makeCaoBackend(IDispatch* engine);
}
#endif
