// 前后端通信封装：前端 <-> C++ WebView2 宿主
// 协议消息：
//   前端 -> 宿主 : { type, reqId, payload }
//   宿主 -> 前端 : { type, reqId, ok, data, message }

const host = (typeof window !== 'undefined' && window.chrome && window.chrome.webview) ? window.chrome.webview : null

let reqSeq = 0
const pending = new Map()

function emitResponse(msg) {
  const { reqId, ok, data, message } = msg
  const resolve = pending.get(reqId)
  if (!resolve) return
  pending.delete(reqId)
  resolve({ ok: !!ok, data: data ?? null, message: message ?? '' })
}

if (host) {
  host.addEventListener('message', (event) => {
    try {
      const msg = typeof event.data === 'string' ? JSON.parse(event.data) : event.data
      emitResponse(msg)
    } catch (e) {
      console.error('[bridge] 解析宿主消息失败', e)
    }
  })
}

// 浏览器开发环境（非 WebView2）的本地 mock，便于脱离宿主调试界面
const mockHandlers = {
  login: (p) => ({ role: p.phone === 'admin' ? 'admin' : 'reader', profile: { phone: p.phone, name: '演示用户' } }),
  register: () => ({ ok: true }),
  searchBooks: () => [],
  listBooks: () => [],
  listCopies: () => [],
  listUsers: () => [],
  listCategories: () => [],
  listParams: () => [],
  myRecords: () => [],
  queryRecordByPhone: () => [],
  queryRecordByCopy: () => [],
  updateProfile: () => ({ ok: true }),
  changePassword: () => ({ ok: true }),
  recharge: (p) => ({ ok: true, data: { balance: 50 + Number(p.amount || 0) } })
}

export function isInHost() {
  return !!host
}

export function call(type, payload = {}) {
  const reqId = `r${++reqSeq}`
  return new Promise((resolve) => {
    if (!host) {
      // 降级：本地 mock，不访问 C++ 后端
      const handler = mockHandlers[type]
      setTimeout(() => {
        resolve(handler ? { ok: true, data: handler(payload), message: '' } : { ok: false, data: null, message: `未实现的接口 ${type}` })
      }, 80)
      return
    }
    pending.set(reqId, resolve)
    host.postMessage(JSON.stringify({ type, reqId, payload }))
  })
}

// 宿主主动推送（如登录态变化、通知）时订阅
export function onHostPush(handler) {
  if (!host) return () => {}
  const listener = (event) => {
    try {
      const msg = typeof event.data === 'string' ? JSON.parse(event.data) : event.data
      if (msg && !msg.reqId) handler(msg)
    } catch (e) {
      console.error('[bridge] 解析推送失败', e)
    }
  }
  host.addEventListener('message', listener)
  return () => host.removeEventListener('message', listener)
}
