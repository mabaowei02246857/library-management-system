// 登录态会话存储：刷新页面后保留当前角色与档案
const KEY = 'library_session'

export function saveSession(role, profile) {
  sessionStorage.setItem(KEY, JSON.stringify({ role, profile: profile || {} }))
}

export function loadSession() {
  try {
    return JSON.parse(sessionStorage.getItem(KEY)) || null
  } catch (e) {
    return null
  }
}

export function clearSession() {
  sessionStorage.removeItem(KEY)
}

export function currentProfile() {
  return loadSession()?.profile || {}
}

// 局部合并更新当前会话档案（资料、余额变更后回写，刷新后仍保留）
export function updateSessionProfile(patch) {
  const sess = loadSession()
  if (!sess) return
  sess.profile = { ...(sess.profile || {}), ...patch }
  sessionStorage.setItem(KEY, JSON.stringify(sess))
}

export function currentRole() {
  return loadSession()?.role || ''
}

// 状态枚举转中文
export const userStatusText = (s) =>
  ({ NORMAL: '正常', DISABLED: '停用', CANCELED: '注销' }[s] || s)

export const copyStatusText = (s) =>
  ({ AVAILABLE: '可借', BORROWED: '已借', DAMAGED: '损坏', LOST: '遗失' }[s] || s)
