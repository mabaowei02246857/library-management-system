import { createRouter, createWebHashHistory } from 'vue-router'
import Login from '@/views/Login.vue'
import Reader from '@/views/Reader.vue'
import Admin from '@/views/Admin.vue'
import { loadSession } from '@/api/session'

const routes = [
  { path: '/', redirect: '/login' },
  { path: '/login', name: 'login', component: Login },
  { path: '/reader', name: 'reader', component: Reader },
  { path: '/admin', name: 'admin', component: Admin }
]

const router = createRouter({
  history: createWebHashHistory(),
  routes
})

// 登录态与角色守卫：未登录回登录页；角色与目标界面不符时拒绝进入
router.beforeEach((to) => {
  const sess = loadSession()
  if (to.name === 'login') return true
  if (!sess || !sess.role) return { name: 'login' }
  if (to.name === 'admin' && sess.role !== 'admin') return { name: 'login' }
  if (to.name === 'reader' && sess.role !== 'reader') return { name: 'login' }
  return true
})

export default router
