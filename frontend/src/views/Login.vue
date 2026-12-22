<template>
  <div class="login-page">
    <div class="login-card">
      <aside class="brand-panel">
        <div class="brand-icon">书</div>
        <div class="brand-slogan">智慧书房<br>一站式借阅</div>
      </aside>

      <div class="form-panel">
        <h1>图书管理系统</h1>
        <p class="subtitle">{{ mode === 'login' ? '读者 / 管理员统一登录' : '读者注册开户' }}</p>

        <form class="form" @submit.prevent="onSubmit">
          <label v-if="mode === 'register'" class="field">
            <span>姓名</span>
            <input v-model="form.name" placeholder="请输入姓名" />
          </label>
          <label class="field">
            <span>手机号</span>
            <input v-model="form.phone" placeholder="请输入手机号" />
          </label>
          <label class="field">
            <span>密码</span>
            <input v-model="form.password" type="password" placeholder="请输入密码" />
          </label>

          <p v-if="error" class="error">{{ error }}</p>
          <button class="primary" type="submit" :disabled="loading">
            {{ loading ? '提交中…' : mode === 'login' ? '登 录' : '注 册' }}
          </button>
          <button type="button" class="link" @click="toggleMode">
            {{ mode === 'login' ? '没有账号？注册开户' : '已有账号？返回登录' }}
          </button>
        </form>
      </div>
    </div>
  </div>
</template>

<script setup>
import { reactive, ref } from 'vue'
import { useRouter } from 'vue-router'
import { call } from '@/api/bridge'
import { saveSession } from '@/api/session'

const router = useRouter()
const mode = ref('login')
const form = reactive({ name: '', phone: '', password: '' })
const loading = ref(false)
const error = ref('')

function toggleMode() {
  error.value = ''
  form.name = ''
  form.password = ''
  mode.value = mode.value === 'login' ? 'register' : 'login'
}

async function onSubmit() {
  error.value = ''
  if (!form.phone || !form.password) {
    error.value = '请输入手机号和密码'
    return
  }
  if (mode.value === 'register') {
    if (!form.name.trim()) { error.value = '请输入姓名'; return }
    if (form.password.length < 6) { error.value = '密码至少 6 位'; return }
    loading.value = true
    const res = await call('register', { name: form.name.trim(), phone: form.phone, password: form.password })
    loading.value = false
    if (!res.ok) { error.value = res.message || '注册失败'; return }
    mode.value = 'login'
    form.name = ''
    form.password = ''
    alert(res.message || '开户成功，请登录')
    return
  }

  loading.value = true
  const res = await call('login', { phone: form.phone, password: form.password })
  loading.value = false
  if (!res.ok) {
    error.value = res.message || '登录失败'
    return
  }
  const role = res.data?.role
  saveSession(role, res.data?.profile)
  router.push(role === 'admin' ? '/admin' : '/reader')
}
</script>

<style scoped>
.login-page {
  width: 100%;
  height: 100%;
  display: flex;
  align-items: center;
  justify-content: flex-end;
  padding-right: clamp(40px, 10vw, 150px);
  position: relative;
  background: url('/bg/bg-login.jpg') center / cover no-repeat;
}
.login-page::before {
  content: '';
  position: absolute;
  inset: 0;
  background: linear-gradient(100deg, rgba(24, 38, 58, 0.5) 0%, rgba(24, 38, 58, 0.1) 55%, rgba(24, 38, 58, 0.05) 100%);
}

.login-card {
  position: relative;
  z-index: 1;
  width: 440px;
  display: flex;
  border-radius: 22px;
  overflow: hidden;
  background: linear-gradient(160deg, rgba(30, 45, 68, 0.78), rgba(16, 26, 44, 0.7));
  backdrop-filter: blur(18px);
  -webkit-backdrop-filter: blur(18px);
  border: 1px solid rgba(255, 255, 255, 0.14);
  box-shadow: 0 28px 64px rgba(10, 22, 40, 0.45), inset 0 1px 0 rgba(255, 255, 255, 0.12);
}

/* 左侧品牌栏 */
.brand-panel {
  flex-shrink: 0;
  width: 132px;
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  gap: 18px;
  padding: 28px 14px;
  background: linear-gradient(180deg, rgba(91, 139, 216, 0.3), rgba(47, 74, 110, 0.12));
  border-right: 1px solid rgba(255, 255, 255, 0.1);
}
.brand-icon {
  width: 60px;
  height: 60px;
  border-radius: 19px;
  background: linear-gradient(135deg, #6aa3ec 0%, #2f4a6e 100%);
  color: #fff;
  font-size: 26px;
  font-weight: 700;
  display: flex;
  align-items: center;
  justify-content: center;
  box-shadow: 0 10px 24px rgba(74, 123, 208, 0.4);
}
.brand-slogan {
  color: #c6d4e6;
  font-size: 12px;
  line-height: 1.8;
  text-align: center;
  letter-spacing: 2px;
}

/* 右侧表单 */
.form-panel {
  flex: 1;
  padding: 30px 28px 26px;
  display: flex;
  flex-direction: column;
  gap: 18px;
}
.form-panel h1 {
  font-size: 21px;
  font-weight: 700;
  color: #fff;
  letter-spacing: 0.5px;
  position: relative;
  padding-bottom: 10px;
}
.form-panel h1::after {
  content: '';
  position: absolute;
  left: 0;
  bottom: 0;
  width: 36px;
  height: 3px;
  border-radius: 2px;
  background: linear-gradient(90deg, #6aa3ec, rgba(106, 163, 236, 0.15));
}
.subtitle {
  color: #a9b9cf;
  font-size: 13px;
  margin-top: -8px;
}

.form {
  display: flex;
  flex-direction: column;
  gap: 15px;
}
.field {
  display: flex;
  flex-direction: column;
  gap: 6px;
  font-size: 12px;
  color: #c3d0e2;
}
.field input {
  width: 100%;
  height: 42px;
  padding: 0 14px;
  border: 1px solid rgba(255, 255, 255, 0.16);
  border-radius: 11px;
  background: rgba(255, 255, 255, 0.08);
  color: #fff;
  font-size: 14px;
  outline: none;
  box-sizing: border-box;
  transition: border-color 0.15s ease, box-shadow 0.15s ease, background 0.15s ease;
}
.field input::placeholder { color: #8497ae; }
.field input:focus {
  border-color: #6ea8ff;
  background: rgba(255, 255, 255, 0.12);
  box-shadow: 0 0 0 3px rgba(110, 168, 255, 0.22);
}

.error {
  color: #ffc2c2;
  font-size: 13px;
  background: rgba(200, 80, 80, 0.22);
  border: 1px solid rgba(255, 150, 150, 0.2);
  border-radius: 9px;
  padding: 8px 12px;
}
.primary {
  height: 44px;
  border: none;
  border-radius: 11px;
  background: linear-gradient(135deg, #5b93e6 0%, #3568b8 100%);
  color: #fff;
  font-size: 15px;
  font-weight: 600;
  letter-spacing: 2px;
  cursor: pointer;
  transition: transform 0.15s ease, filter 0.15s ease;
}
.primary:hover { filter: brightness(1.08); }
.primary:active { transform: translateY(1px); }
.primary:disabled { opacity: 0.6; cursor: not-allowed; }

.link {
  border: none;
  background: none;
  color: #8fc0ff;
  font-size: 13px;
  cursor: pointer;
  align-self: center;
  padding: 4px 6px;
}
.link:hover { text-decoration: underline; }

@media (max-width: 560px) {
  .login-page {
    justify-content: center;
    padding-right: 20px;
    padding-left: 20px;
  }
  .brand-panel { display: none; }
}
</style>
