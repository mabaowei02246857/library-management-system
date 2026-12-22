<template>
  <div class="page">
    <aside class="side">
      <h2>管理员后台</h2>
      <nav>
        <button :class="{ active: tab === 'users' }" @click="switchTab('users')">用户管理</button>
        <button :class="{ active: tab === 'books' }" @click="switchTab('books')">馆藏管理</button>
        <button :class="{ active: tab === 'records' }" @click="switchTab('records')">借阅管理</button>
        <button :class="{ active: tab === 'params' }" @click="switchTab('params')">基础信息维护</button>
      </nav>
      <button class="logout" @click="onLogout">退出登录</button>
    </aside>

    <section class="main">
      <!-- 用户管理 -->
      <div v-if="tab === 'users'">
        <h3>读者用户管理</h3>
        <div class="form-row">
          <input v-model="userQuery" placeholder="手机号 / 姓名" @keyup.enter="loadUsers" />
          <select v-model="userStatus">
            <option value="">全部状态</option>
            <option value="NORMAL">正常</option>
            <option value="DISABLED">停用</option>
            <option value="CANCELED">注销</option>
          </select>
          <button class="primary" @click="loadUsers">查询</button>
        </div>
        <div class="form-row">
          <input v-model="newUser.name" placeholder="姓名" />
          <input v-model="newUser.phone" placeholder="手机号" />
          <input v-model="newUser.password" placeholder="初始密码" />
          <button class="primary" @click="addUser">新增读者</button>
        </div>
        <table>
          <thead>
            <tr><th>手机号</th><th>姓名</th><th>余额</th><th>已借</th><th>状态</th><th>操作</th></tr>
          </thead>
          <tbody>
            <tr v-for="u in users" :key="u.phone">
              <td>{{ u.phone }}</td><td>{{ u.name }}</td>
              <td>{{ (u.balance ?? 0).toFixed(2) }}</td><td>{{ u.borrowedNum }}</td>
              <td>{{ userStatusText(u.status) }}</td>
              <td><button class="danger" @click="removeUser(u.phone)">删除</button></td>
            </tr>
            <tr v-if="!users.length"><td colspan="6" class="empty">暂无读者</td></tr>
          </tbody>
        </table>
      </div>

      <!-- 馆藏管理 -->
      <div v-else-if="tab === 'books'">
        <h3>书目信息</h3>
        <div class="form-row">
          <select v-model="bookQuery.categoryId">
            <option value="">全部分类</option>
            <option v-for="c in categories" :key="c.categoryId" :value="c.categoryId">{{ c.categoryName }}</option>
          </select>
          <input v-model="bookQuery.keyword" placeholder="书名 / 作者 / 编号" @keyup.enter="loadBooks" />
          <button class="primary" @click="loadBooks">查询</button>
        </div>
        <table>
          <thead>
            <tr><th>编号</th><th>书名</th><th>作者</th><th>类别</th><th>价格</th><th>总册</th><th>可借</th><th>操作</th></tr>
          </thead>
          <tbody>
            <tr v-for="b in books" :key="b.bookId">
              <td>{{ b.bookId }}</td><td>{{ b.bookName }}</td><td>{{ b.author }}</td>
              <td>{{ b.categoryName }}</td><td>{{ b.price?.toFixed(2) }}</td>
              <td>{{ b.totalNum }}</td><td>{{ b.availableNum }}</td>
              <td><button @click="startEdit(b)">修改</button></td>
            </tr>
            <tr v-if="!books.length"><td colspan="8" class="empty">暂无书目</td></tr>
          </tbody>
        </table>

        <div v-if="editing.bookId" class="card">
          <h4>修改书目 {{ editing.bookId }}</h4>
          <div class="form-row">
            <input v-model="editing.bookName" placeholder="书名" />
            <input v-model="editing.author" placeholder="作者" />
            <select v-model="editing.categoryId">
              <option v-for="c in categories" :key="c.categoryId" :value="c.categoryId">{{ c.categoryName }}</option>
            </select>
            <input v-model="editing.publisher" placeholder="出版社" />
            <input v-model="editing.publishTime" placeholder="出版时间（如 2018-06）" />
            <input v-model.number="editing.price" type="number" placeholder="价格" />
            <button class="primary" @click="saveBook">保存修改</button>
            <button @click="editing.bookId = ''">取消</button>
          </div>
        </div>

        <h3>图书入库</h3>
        <div class="form-row">
          <select v-model="stock.bookId">
            <option value="">选择书目</option>
            <option v-for="b in books" :key="b.bookId" :value="b.bookId">{{ b.bookName }}</option>
          </select>
          <input v-model.number="stock.count" type="number" min="1" placeholder="入库数量" />
          <input v-model="stock.location" placeholder="存放位置" />
          <button class="primary" @click="stockIn">入库</button>
        </div>

        <h3>图书出库</h3>
        <div class="form-row">
          <select v-model="outForm.copyId">
            <option value="">选择副本</option>
            <option v-for="c in copies" :key="c.copyId" :value="c.copyId">
              {{ c.copyId }}（{{ c.bookName }} · {{ copyStatusText(c.copyStatus) }}）
            </option>
          </select>
          <select v-model="outForm.reason">
            <option value="damaged">损坏</option>
            <option value="lost">遗失</option>
          </select>
          <button class="primary" @click="stockOut">出库</button>
        </div>
      </div>

      <!-- 借阅管理 -->
      <div v-else-if="tab === 'records'">
        <h3>借阅记录查询</h3>
        <div class="form-row">
          <select v-model="queryMode">
            <option value="phone">按手机号</option>
            <option value="copyId">按副本编号</option>
          </select>
          <input v-model="queryValue" :placeholder="queryMode === 'phone' ? '读者手机号' : '副本编号'" />
          <button class="primary" @click="queryRecords">查询</button>
        </div>
        <table>
          <thead>
            <tr><th>借阅编号</th><th>手机号</th><th>书名</th><th>副本</th><th>借出时间</th><th>应还时间</th><th>归还时间</th><th>罚金</th><th>状态</th><th>操作</th></tr>
          </thead>
          <tbody>
            <tr v-for="r in records" :key="r.borrowId">
              <td>{{ r.borrowId }}</td><td>{{ r.phone }}</td><td>{{ r.bookName }}</td>
              <td>{{ r.copyId }}</td><td>{{ r.borrowTime }}</td><td>{{ r.dueTime }}</td>
              <td>{{ r.returnTime || '—' }}</td><td>{{ (r.fine ?? 0).toFixed(2) }}</td>
              <td>{{ r.returned ? '已归还' : copyStatusText(r.copyStatus) }}</td>
              <td class="ops">
                <button :disabled="r.returned" @click="doReturn(r)">归还</button>
                <button
                  :disabled="r.returned || (r.copyStatus !== 'DAMAGED' && r.copyStatus !== 'LOST')"
                  :title="r.copyStatus === 'DAMAGED' || r.copyStatus === 'LOST' ? '结算赔偿' : '需先在馆藏管理中登记损坏/遗失出库'"
                  @click="doCompensate(r)">赔偿</button>
                <button @click="startEditRecord(r)">更正</button>
                <button class="danger" @click="removeRecord(r)">删除</button>
              </td>
            </tr>
            <tr v-if="!records.length"><td colspan="10" class="empty">暂无记录</td></tr>
          </tbody>
        </table>

        <div v-if="recordEdit.borrowId" class="card">
          <h4>更正记录 {{ recordEdit.borrowId }}</h4>
          <div class="form-row">
            <label>罚金</label>
            <input v-model.number="recordEdit.fine" type="number" min="0" step="0.01" />
            <label>续借次数</label>
            <input v-model.number="recordEdit.renewCount" type="number" min="0" />
            <label>应还时间</label>
            <input v-model="recordEdit.dueTime" placeholder="YYYY-MM-DD HH:MM:SS" />
            <input v-model="recordEdit.remark" placeholder="备注" />
            <button class="primary" @click="saveRecord">保存更正</button>
            <button @click="recordEdit.borrowId = ''">取消</button>
          </div>
        </div>
      </div>

      <!-- 基础信息维护 -->
      <div v-else>
        <h3>图书类别维护</h3>
        <div class="form-row">
          <input v-model="newCat.name" placeholder="类别名称" />
          <input v-model="newCat.remark" placeholder="备注" />
          <button class="primary" @click="submitCategory">{{ editingCatId ? '保存修改' : '新增类别' }}</button>
          <button v-if="editingCatId" @click="cancelCatEdit">取消</button>
        </div>
        <table>
          <thead>
            <tr><th>编号</th><th>类别名称</th><th>备注</th><th>操作</th></tr>
          </thead>
          <tbody>
            <tr v-for="c in categories" :key="c.categoryId">
              <td>{{ c.categoryId }}</td><td>{{ c.categoryName }}</td><td>{{ c.remark }}</td>
              <td>
                <button @click="startEditCategory(c)">修改</button>
                <button class="danger" @click="removeCategory(c)">删除</button>
              </td>
            </tr>
          </tbody>
        </table>

        <h3>借阅参数设置</h3>
        <table>
          <thead>
            <tr><th>参数键</th><th>参数值</th><th>说明</th><th>操作</th></tr>
          </thead>
          <tbody>
            <tr v-for="p in params" :key="p.paramKey">
              <td>{{ p.paramKey }}</td>
              <td><input v-model="p.paramValue" class="param-input" /></td>
              <td>{{ p.description }}</td>
              <td><button class="primary" @click="saveParam(p)">保存</button></td>
            </tr>
          </tbody>
        </table>
      </div>
    </section>
  </div>
</template>

<script setup>
import { ref, reactive, onMounted } from 'vue'
import { useRouter } from 'vue-router'
import { call } from '@/api/bridge'
import { currentProfile, clearSession, userStatusText, copyStatusText } from '@/api/session'

const router = useRouter()
const profile = ref(currentProfile())
const adminId = profile.value.phone || ''
const tab = ref('users')

const users = ref([])
const books = ref([])
const copies = ref([])
const categories = ref([])
const params = ref([])
const records = ref([])

const newUser = reactive({ name: '', phone: '', password: '' })
const userQuery = ref('')
const userStatus = ref('')
const bookQuery = reactive({ keyword: '', categoryId: '' })
const editing = reactive({ bookId: '', bookName: '', author: '', categoryId: '', publisher: '', publishTime: '', price: 0 })
const stock = reactive({ bookId: '', count: 1, location: '' })
const outForm = reactive({ copyId: '', reason: 'damaged' })
const queryMode = ref('phone')
const queryValue = ref('')
const newCat = reactive({ categoryId: '', name: '', remark: '' })
const editingCatId = ref('')
const recordEdit = reactive({ borrowId: '', fine: 0, renewCount: 0, dueTime: '', remark: '' })

async function loadUsers() {
  const r = await call('listUsers', { keyword: userQuery.value, status: userStatus.value })
  users.value = r.ok ? r.data : []
}
async function loadBooks() {
  const r = await call('listBooks', { keyword: bookQuery.keyword, categoryId: bookQuery.categoryId })
  books.value = r.ok ? r.data : []
}
async function loadCopies() {
  const r = await call('listCopies', {})
  copies.value = r.ok ? r.data : []
}
async function loadCats() {
  const r = await call('listCategories')
  categories.value = r.ok ? r.data : []
}
async function loadParams() {
  const r = await call('listParams')
  params.value = r.ok ? r.data : []
}

function switchBtn(name, loader) {
  tab.value = name
  if (loader) loader()
}
function switchTab(name) {
  if (name === 'users') switchBtn(name, loadUsers)
  else if (name === 'books') switchBtn(name, () => { loadBooks(); loadCopies(); loadCats() })
  else if (name === 'records') switchBtn(name)
  else switchBtn(name, () => { loadCats(); loadParams() })
}

async function addUser() {
  if (!newUser.phone) { alert('请输入手机号'); return }
  const r = await call('addUser', { name: newUser.name, phone: newUser.phone, password: newUser.password })
  alert(r.message || (r.ok ? '新增成功' : '新增失败'))
  if (r.ok) { newUser.name = ''; newUser.phone = ''; newUser.password = ''; loadUsers() }
}
async function removeUser(phone) {
  if (!confirm(`确认删除读者 ${phone}？`)) return
  const r = await call('deleteUser', { phone })
  alert(r.message || (r.ok ? '删除成功' : '删除失败'))
  if (r.ok) loadUsers()
}

function startEdit(b) {
  Object.assign(editing, {
    bookId: b.bookId, bookName: b.bookName, author: b.author,
    categoryId: b.categoryId, publisher: b.publisher || '',
    publishTime: b.publishTime || '', price: b.price
  })
}
async function saveBook() {
  const r = await call('updateBook', { ...editing })
  alert(r.message || (r.ok ? '保存成功' : '保存失败'))
  if (r.ok) { editing.bookId = ''; loadBooks() }
}
async function stockIn() {
  if (!stock.bookId) { alert('请选择书目'); return }
  const r = await call('stockIn', { bookId: stock.bookId, count: Number(stock.count), location: stock.location })
  alert(r.message || (r.ok ? '入库成功' : '入库失败'))
  if (r.ok) { stock.location = ''; loadBooks(); loadCopies() }
}
async function stockOut() {
  if (!outForm.copyId) { alert('请选择副本'); return }
  const r = await call('stockOut', { copyId: outForm.copyId, reason: outForm.reason })
  alert(r.message || (r.ok ? '出库成功' : '出库失败'))
  if (r.ok) { outForm.copyId = ''; loadCopies(); loadBooks() }
}

async function queryRecords() {
  if (!queryValue.value) { alert('请输入查询条件'); return }
  const type = queryMode.value === 'phone' ? 'queryRecordByPhone' : 'queryRecordByCopy'
  const payload = queryMode.value === 'phone' ? { phone: queryValue.value } : { copyId: queryValue.value }
  const r = await call(type, payload)
  records.value = r.ok ? r.data : []
}
async function doReturn(r) {
  const res = await call('returnBook', { borrowId: r.borrowId, adminId })
  alert(res.message || (res.ok ? '归还成功' : '归还失败'))
  if (res.ok) queryRecords()
}
async function doCompensate(r) {
  const res = await call('compensate', { borrowId: r.borrowId })
  alert(res.message || (res.ok ? '赔偿结算完成' : '赔偿失败'))
  if (res.ok) queryRecords()
}
async function removeRecord(r) {
  if (!confirm(`确认删除记录 ${r.borrowId}？`)) return
  const res = await call('deleteRecord', { borrowId: r.borrowId, adminId })
  alert(res.message || (res.ok ? '删除成功' : '删除失败'))
  if (res.ok) queryRecords()
}

function startEditRecord(r) {
  Object.assign(recordEdit, {
    borrowId: r.borrowId, fine: r.fine ?? 0, renewCount: r.renewCount ?? 0,
    dueTime: r.dueTime || '', remark: r.remark || ''
  })
}
async function saveRecord() {
  const res = await call('updateRecord', {
    borrowId: recordEdit.borrowId, adminId,
    fine: Number(recordEdit.fine), renewCount: Number(recordEdit.renewCount),
    dueTime: recordEdit.dueTime, remark: recordEdit.remark
  })
  alert(res.message || (res.ok ? '更正成功' : '更正失败'))
  if (res.ok) { recordEdit.borrowId = ''; queryRecords() }
}

function startEditCategory(c) {
  editingCatId.value = c.categoryId
  newCat.categoryId = c.categoryId
  newCat.name = c.categoryName
  newCat.remark = c.remark
}
function cancelCatEdit() {
  editingCatId.value = ''
  newCat.categoryId = ''
  newCat.name = ''
  newCat.remark = ''
}
async function submitCategory() {
  if (!newCat.name.trim()) { alert('请输入类别名称'); return }
  const action = editingCatId.value ? 'update' : 'add'
  const category = editingCatId.value
    ? { categoryId: editingCatId.value, categoryName: newCat.name.trim(), remark: newCat.remark }
    : { categoryName: newCat.name.trim(), remark: newCat.remark }
  const r = await call('saveCategory', { action, category })
  alert(r.message || (r.ok ? '保存成功' : '保存失败'))
  if (r.ok) { cancelCatEdit(); loadCats() }
}
async function removeCategory(c) {
  if (!confirm(`确认删除类别 ${c.categoryName}？`)) return
  const r = await call('saveCategory', { action: 'delete', category: { categoryId: c.categoryId } })
  alert(r.message || (r.ok ? '删除成功' : '删除失败'))
  if (r.ok) loadCats()
}
async function saveParam(p) {
  const r = await call('saveParam', { key: p.paramKey, value: String(p.paramValue) })
  alert(r.message || (r.ok ? '参数已保存' : '保存失败'))
}

function onLogout() {
  clearSession()
  router.push('/login')
}

onMounted(loadUsers)
</script>

<style scoped>
.page {
  display: flex;
  width: 100%;
  height: 100%;
  background: url('/bg/bg-app.jpg') center / cover no-repeat fixed;
}
.side {
  width: 200px; background: #2f3a4d; color: #fff;
  padding: 20px 12px; display: flex; flex-direction: column; gap: 16px;
}
.side h2 { font-size: 16px; }
nav { display: flex; flex-direction: column; gap: 8px; }
nav button, .logout {
  border: none; background: transparent; color: #dfe6f0;
  text-align: left; padding: 10px 12px; border-radius: 8px; font-size: 14px;
}
nav button.active { background: #4a7bd0; color: #fff; }
.logout { margin-top: auto; }
.main { flex: 1; padding: 24px; overflow: auto; }
h3 { margin: 16px 0 12px; }
h3:first-child { margin-top: 0; }
h4 { margin-bottom: 8px; }
.form-row { display: flex; flex-wrap: wrap; gap: 10px; margin-bottom: 16px; align-items: center; }
.form-row input, .form-row select {
  height: 36px; padding: 0 12px; border: 1px solid #d0d4dc; border-radius: 8px; background: #fff;
}
.form-row input { width: 180px; }
.form-row select { width: 160px; }
.form-row label { font-size: 13px; color: #44506a; }
.primary {
  height: 36px; padding: 0 18px; border: none; border-radius: 8px;
  background: #4a7bd0; color: #fff;
}
.danger { border: none; background: #fbecec; color: #a33; border-radius: 6px; padding: 4px 10px; }
table { width: 100%; border-collapse: collapse; background: #fff; border-radius: 8px; overflow: hidden; margin-bottom: 8px; }
th, td { padding: 10px 12px; border-bottom: 1px solid #eceef2; font-size: 14px; text-align: left; }
td button { border: none; background: #eef3fb; color: #35598f; border-radius: 6px; padding: 4px 10px; margin-right: 6px; }
td button:disabled { opacity: 0.5; cursor: not-allowed; }
.ops { white-space: nowrap; }
.empty { text-align: center; color: #999; padding: 24px; }
.card { background: #fff; border-radius: 8px; padding: 16px; margin-bottom: 16px; }
.param-input { width: 120px; height: 32px; padding: 0 8px; border: 1px solid #d0d4dc; border-radius: 6px; }
</style>
