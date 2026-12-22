<template>
  <div class="page">
    <aside class="side">
      <h2>读者服务</h2>
      <nav>
        <button :class="{ active: tab === 'search' }" @click="tab = 'search'">图书检索</button>
        <button :class="{ active: tab === 'records' }" @click="onRecords">我的借阅</button>
        <button :class="{ active: tab === 'account' }" @click="tab = 'account'">账户管理</button>
      </nav>
      <button class="logout" @click="onLogout">退出登录</button>
    </aside>

    <section class="main">
      <!-- 图书检索 -->
      <div v-if="tab === 'search'">
        <h3>图书检索</h3>
        <div class="toolbar">
          <select v-model="categoryId">
            <option value="">全部分类</option>
            <option v-for="c in categories" :key="c.categoryId" :value="c.categoryId">{{ c.categoryName }}</option>
          </select>
          <input v-model="keyword" placeholder="按书名 / 作者 / 编号查询" @keyup.enter="onSearch" />
          <button class="primary" @click="onSearch">查询</button>
        </div>
        <table>
          <thead>
            <tr><th>编号</th><th>书名</th><th>作者</th><th>类别</th><th>可借册数</th><th>操作</th></tr>
          </thead>
          <tbody>
            <tr v-for="b in books" :key="b.bookId">
              <td>{{ b.bookId }}</td><td>{{ b.bookName }}</td><td>{{ b.author }}</td>
              <td>{{ b.categoryName }}</td><td>{{ b.availableNum }}</td>
              <td>
                <button :disabled="!b.copyId" @click="onBorrow(b)">借书</button>
              </td>
            </tr>
            <tr v-if="!books.length"><td colspan="6" class="empty">暂无图书</td></tr>
          </tbody>
        </table>
      </div>

      <!-- 我的借阅 -->
      <div v-else-if="tab === 'records'">
        <h3>我的借阅与罚金</h3>
        <table>
          <thead>
            <tr><th>借阅编号</th><th>书名</th><th>副本编号</th><th>应还时间</th><th>续借次数</th><th>罚金</th><th>状态</th><th>操作</th></tr>
          </thead>
          <tbody>
            <tr v-for="r in records" :key="r.borrowId">
              <td>{{ r.borrowId }}</td><td>{{ r.bookName }}</td><td>{{ r.copyId }}</td>
              <td>{{ r.dueTime }}</td><td>{{ r.renewCount }}</td><td>{{ r.fine?.toFixed(2) }}</td>
              <td>{{ r.returned ? '已归还' : copyStatusText(r.copyStatus) }}</td>
              <td><button :disabled="r.returned" @click="onRenew(r)">续借</button></td>
            </tr>
            <tr v-if="!records.length"><td colspan="8" class="empty">暂无借阅记录</td></tr>
          </tbody>
        </table>
      </div>

      <!-- 账户管理 -->
      <div v-else class="account">
        <!-- 概览 -->
        <div class="card overview">
          <div class="avatar">{{ avatarText }}</div>
          <div class="overview-info">
            <div class="name-row">
              <span class="name">{{ profile.name || '未命名' }}</span>
              <span class="badge role">读者</span>
              <span class="badge" :class="statusClass">{{ statusText }}</span>
            </div>
            <div class="meta-grid">
              <div class="meta"><label>手机号</label><span>{{ profile.phone || '--' }}</span></div>
              <div class="meta"><label>当前已借</label><span>{{ profile.borrowedNum ?? 0 }} 册</span></div>
              <div class="meta"><label>账户余额</label><span class="balance">{{ (profile.balance ?? 0).toFixed(2) }} 元</span></div>
            </div>
          </div>
        </div>

        <!-- 个人资料 -->
        <div class="card">
          <div class="card-head"><h4>个人资料</h4></div>
          <p v-if="profileMsg.text" class="msg" :class="profileMsg.type">{{ profileMsg.text }}</p>
          <div class="field-row">
            <label>姓名</label>
            <div class="field-control">
              <template v-if="!editingName">
                <span class="readonly">{{ profile.name || '--' }}</span>
                <button class="link-btn" @click="startEditName">编辑</button>
              </template>
              <template v-else>
                <input v-model="nameDraft" maxlength="20" placeholder="请输入姓名" />
                <button class="primary sm" :disabled="nameSaving" @click="saveName">保存</button>
                <button class="ghost sm" @click="cancelEditName">取消</button>
              </template>
            </div>
          </div>
          <div class="field-row">
            <label>手机号</label>
            <div class="field-control">
              <span class="readonly">{{ profile.phone || '--' }}</span>
              <span class="tip">手机号为登录账号，不可自助修改</span>
            </div>
          </div>
        </div>

        <!-- 修改密码 -->
        <div class="card">
          <div class="card-head"><h4>修改密码</h4></div>
          <p v-if="pwdMsg.text" class="msg" :class="pwdMsg.type">{{ pwdMsg.text }}</p>
          <div class="field-row">
            <label>原密码</label>
            <div class="field-control pwd">
              <input v-model="pwd.old" :type="showPwd ? 'text' : 'password'" placeholder="请输入原密码" />
              <button class="link-btn" type="button" @click="showPwd = !showPwd">{{ showPwd ? '隐藏' : '显示' }}</button>
            </div>
          </div>
          <div class="field-row">
            <label>新密码</label>
            <div class="field-control">
              <input v-model="pwd.neu" :type="showPwd ? 'text' : 'password'" placeholder="至少 6 位" />
            </div>
          </div>
          <div class="field-row">
            <label>确认新密码</label>
            <div class="field-control">
              <input v-model="pwd.confirm" :type="showPwd ? 'text' : 'password'" placeholder="再次输入新密码" />
            </div>
          </div>
          <div class="actions">
            <button class="primary" :disabled="pwdLoading" @click="onChangePwd">{{ pwdLoading ? '提交中…' : '修改密码' }}</button>
          </div>
        </div>

        <!-- 账户充值 -->
        <div class="card">
          <div class="card-head"><h4>账户充值</h4></div>
          <p v-if="rechargeMsg.text" class="msg" :class="rechargeMsg.type">{{ rechargeMsg.text }}</p>
          <div class="field-row">
            <label>充值金额</label>
            <div class="field-control">
              <input v-model="amount" type="number" min="0.01" step="0.01" placeholder="请输入金额" />
              <div class="quick">
                <button v-for="q in quickAmounts" :key="q" class="chip" type="button" @click="amount = String(q)">{{ q }} 元</button>
              </div>
            </div>
          </div>
          <div class="actions">
            <button class="primary" :disabled="rechargeLoading" @click="onRecharge">{{ rechargeLoading ? '充值中…' : '确认充值' }}</button>
          </div>
        </div>
      </div>
    </section>
  </div>
</template>

<script setup>
import { ref, reactive, computed, onMounted } from 'vue'
import { useRouter } from 'vue-router'
import { call } from '@/api/bridge'
import { currentProfile, clearSession, copyStatusText, userStatusText, updateSessionProfile } from '@/api/session'

const router = useRouter()
const profile = ref(currentProfile())
const phone = profile.value.phone || ''
const tab = ref('search')
const keyword = ref('')
const categoryId = ref('')
const categories = ref([])
const books = ref([])
const records = ref([])

// ---- 概览 ----
const statusText = computed(() => userStatusText(profile.value.status) || '正常')
const statusClass = computed(() =>
  ({ NORMAL: 'ok', DISABLED: 'warn', CANCELED: 'mute' }[profile.value.status] || 'ok'))
const avatarText = computed(() => (profile.value.name || '读').trim().charAt(0) || '读')

// ---- 资料内联编辑 ----
const editingName = ref(false)
const nameDraft = ref('')
const nameSaving = ref(false)
const profileMsg = ref({ type: '', text: '' })

// ---- 修改密码 ----
const pwd = reactive({ old: '', neu: '', confirm: '' })
const showPwd = ref(false)
const pwdLoading = ref(false)
const pwdMsg = ref({ type: '', text: '' })

// ---- 充值 ----
const amount = ref('')
const rechargeLoading = ref(false)
const rechargeMsg = ref({ type: '', text: '' })
const quickAmounts = [10, 20, 50, 100]

let msgTimer = null
function flash(msgRef, type, text) {
  msgRef.value = { type, text }
  if (msgTimer) clearTimeout(msgTimer)
  msgTimer = setTimeout(() => { msgRef.value = { type: '', text: '' } }, 3000)
}

async function loadCats() {
  const r = await call('listCategories')
  categories.value = r.ok ? r.data : []
}

async function onSearch() {
  const res = await call('searchBooks', { keyword: keyword.value, categoryId: categoryId.value })
  books.value = res.ok ? res.data : []
}

onMounted(loadCats)

async function onRecords() {
  tab.value = 'records'
  const res = await call('myRecords', { phone })
  records.value = res.ok ? res.data : []
}

async function onBorrow(b) {
  if (!b.copyId) { alert('该图书暂无可借副本'); return }
  const res = await call('borrow', { phone, copyId: b.copyId })
  alert(res.message || (res.ok ? '借书成功' : '借书失败'))
  if (res.ok) {
    profile.value.borrowedNum = (profile.value.borrowedNum || 0) + 1
    updateSessionProfile({ borrowedNum: profile.value.borrowedNum })
    onSearch()
  }
}

async function onRenew(r) {
  const res = await call('renew', { borrowId: r.borrowId })
  alert(res.message || (res.ok ? '续借成功' : '续借失败'))
  if (res.ok) onRecords()
}

// ---- 资料编辑 ----
function startEditName() {
  nameDraft.value = profile.value.name || ''
  editingName.value = true
  profileMsg.value = { type: '', text: '' }
}

function cancelEditName() {
  editingName.value = false
  nameDraft.value = ''
}

async function saveName() {
  const name = nameDraft.value.trim()
  if (!name) { flash(profileMsg, 'error', '姓名不能为空'); return }
  nameSaving.value = true
  const res = await call('updateProfile', { phone, name })
  nameSaving.value = false
  if (!res.ok) { flash(profileMsg, 'error', res.message || '保存失败'); return }
  profile.value.name = name
  updateSessionProfile({ name })
  editingName.value = false
  flash(profileMsg, 'success', '资料已保存')
}

// ---- 修改密码 ----
async function onChangePwd() {
  pwdMsg.value = { type: '', text: '' }
  if (!pwd.old) { flash(pwdMsg, 'error', '请输入原密码'); return }
  if (pwd.neu.length < 6) { flash(pwdMsg, 'error', '新密码至少 6 位'); return }
  if (pwd.neu !== pwd.confirm) { flash(pwdMsg, 'error', '两次输入的新密码不一致'); return }
  pwdLoading.value = true
  const res = await call('changePassword', { phone, oldPassword: pwd.old, newPassword: pwd.neu })
  pwdLoading.value = false
  if (!res.ok) { flash(pwdMsg, 'error', res.message || '修改失败'); return }
  pwd.old = ''; pwd.neu = ''; pwd.confirm = ''
  flash(pwdMsg, 'success', '密码修改成功')
}

// ---- 充值 ----
async function onRecharge() {
  const value = Number(amount.value)
  if (!value || value <= 0) { flash(rechargeMsg, 'error', '请输入合法的充值金额'); return }
  rechargeLoading.value = true
  const res = await call('recharge', { phone, amount: value })
  rechargeLoading.value = false
  if (!res.ok) { flash(rechargeMsg, 'error', res.message || '充值失败'); return }
  const balance = res.data?.balance ?? (profile.value.balance ?? 0) + value
  profile.value.balance = balance
  updateSessionProfile({ balance })
  amount.value = ''
  flash(rechargeMsg, 'success', '充值成功')
}

function onLogout() {
  clearSession()
  router.push('/login')
}
</script>

<style scoped>
.page {
  display: flex;
  width: 100%;
  height: 100%;
  background: url('/bg/bg-app.jpg') center / cover no-repeat fixed;
}
.side {
  width: 200px;
  background: #2f3a4d;
  color: #fff;
  padding: 20px 12px;
  display: flex;
  flex-direction: column;
  gap: 16px;
}
.side h2 { font-size: 16px; }
nav { display: flex; flex-direction: column; gap: 8px; }
nav button, .logout {
  border: none;
  background: transparent;
  color: #dfe6f0;
  text-align: left;
  padding: 10px 12px;
  border-radius: 8px;
  font-size: 14px;
}
nav button.active { background: #4a7bd0; color: #fff; }
.logout { margin-top: auto; }
.main { flex: 1; padding: 24px; overflow: auto; }
h3 { margin-bottom: 16px; }
.toolbar { display: flex; gap: 10px; margin-bottom: 16px; }
.toolbar input {
  width: 280px; height: 36px; padding: 0 12px;
  border: 1px solid #d0d4dc; border-radius: 8px;
}
.toolbar select {
  height: 36px; padding: 0 12px; border: 1px solid #d0d4dc; border-radius: 8px; background: #fff;
}
.primary {
  height: 36px; padding: 0 18px; border: none; border-radius: 8px;
  background: #4a7bd0; color: #fff; cursor: pointer;
}
.primary:disabled { opacity: 0.6; cursor: not-allowed; }
.primary.sm { height: 32px; padding: 0 14px; font-size: 13px; }
.ghost.sm {
  height: 32px; padding: 0 14px; font-size: 13px; border-radius: 8px;
  border: 1px solid #d0d4dc; background: #fff; color: #555; cursor: pointer;
}
table { width: 100%; border-collapse: collapse; background: #fff; border-radius: 8px; overflow: hidden; }
th, td { padding: 10px 12px; border-bottom: 1px solid #eceef2; font-size: 14px; text-align: left; }
td button { border: none; background: #eef3fb; color: #35598f; border-radius: 6px; padding: 4px 10px; cursor: pointer; }
td button:disabled { opacity: 0.5; cursor: not-allowed; }
.empty { text-align: center; color: #999; padding: 24px; }

/* ---- 账户页 ---- */
.account { display: flex; flex-direction: column; gap: 16px; max-width: 720px; }
.card {
  background: #fff; border-radius: 12px; padding: 20px;
  box-shadow: 0 2px 10px rgba(31, 45, 71, 0.06);
  display: flex; flex-direction: column; gap: 14px;
}
.card-head h4 { font-size: 15px; color: #2f3a4d; }

/* 概览 */
.overview { flex-direction: row; align-items: center; gap: 18px; }
.avatar {
  width: 64px; height: 64px; border-radius: 50%;
  background: #4a7bd0; color: #fff; font-size: 26px;
  display: flex; align-items: center; justify-content: center; flex-shrink: 0;
}
.overview-info { flex: 1; display: flex; flex-direction: column; gap: 12px; }
.name-row { display: flex; align-items: center; gap: 10px; }
.name { font-size: 18px; font-weight: 600; color: #212121; }
.badge {
  font-size: 12px; padding: 2px 10px; border-radius: 10px;
  background: #eef3fb; color: #35598f;
}
.badge.role { background: #2f3a4d; color: #fff; }
.badge.ok { background: #e8f5ec; color: #2e7d43; }
.badge.warn { background: #fff4e5; color: #b26a00; }
.badge.mute { background: #eee; color: #777; }
.meta-grid { display: flex; flex-wrap: wrap; gap: 28px; }
.meta { display: flex; flex-direction: column; gap: 2px; }
.meta label { font-size: 12px; color: #8a93a3; }
.meta span { font-size: 14px; color: #212121; }
.meta .balance { color: #4a7bd0; font-weight: 600; }

/* 表单行 */
.field-row { display: flex; align-items: flex-start; gap: 14px; }
.field-row label {
  width: 96px; flex-shrink: 0; font-size: 14px; color: #44506a; line-height: 36px;
}
.field-control { flex: 1; display: flex; flex-wrap: wrap; align-items: center; gap: 10px; }
.field-control input {
  height: 36px; padding: 0 12px; border: 1px solid #d0d4dc; border-radius: 8px;
  font-size: 14px; outline: none; background: #fff;
}
.field-control input:focus { border-color: #4a7bd0; }
.field-control.pwd input { flex: 1; min-width: 200px; }
.readonly {
  height: 36px; line-height: 36px; padding: 0 12px; border-radius: 8px;
  background: #f3f5f8; color: #555; font-size: 14px;
}
.tip { font-size: 12px; color: #8a93a3; }
.link-btn {
  border: none; background: none; color: #4a7bd0; font-size: 13px;
  cursor: pointer; padding: 4px 6px;
}
.link-btn:hover { text-decoration: underline; }
.quick { display: flex; gap: 8px; }
.chip {
  height: 32px; padding: 0 12px; border-radius: 8px; border: 1px solid #d0d4dc;
  background: #fff; color: #35598f; font-size: 13px; cursor: pointer;
}
.chip:hover { background: #eef3fb; }
.actions { display: flex; gap: 10px; }

/* 反馈消息 */
.msg { font-size: 13px; border-radius: 8px; padding: 8px 12px; }
.msg.success { background: #e8f5ec; color: #2e7d43; }
.msg.error { background: #fbecec; color: #a33; }
</style>
