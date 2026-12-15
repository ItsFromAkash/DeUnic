import { useRef, useState, type FormEvent } from 'react'
import {
  ArrowRight,
  CheckCircle2,
  Database,
  Eye,
  EyeOff,
  LockKeyhole,
  ShieldCheck,
  Sparkles,
} from 'lucide-react'
import {
  requestAuthentication,
  type AuthMethod,
} from '@/bridge'
import './App.css'

type Message = {
  kind: 'success' | 'error'
  text: string
}

export function App() {
  const [mode, setMode] = useState<AuthMethod>('login')
  const [email, setEmail] = useState('')
  const [password, setPassword] = useState('')
  const [confirmPassword, setConfirmPassword] = useState('')
  const [showPassword, setShowPassword] = useState(false)
  const [isSubmitting, setIsSubmitting] = useState(false)
  const [message, setMessage] = useState<Message | null>(null)
  const submitInProgress = useRef(false)

  async function handleSubmit(event: FormEvent<HTMLFormElement>) {
    event.preventDefault()
    if (submitInProgress.current) return
    setMessage(null)

    if (mode === 'register' && password !== confirmPassword) {
      setMessage({ kind: 'error', text: 'The two passwords do not match.' })
      return
    }

    submitInProgress.current = true
    setIsSubmitting(true)
    try {
      const result = await requestAuthentication(mode, email, password)
      setMessage({
        kind: result.success ? 'success' : 'error',
        text: result.message,
      })
      if (result.success && mode === 'login') {
        setPassword('')
      }
    } catch (error) {
      setMessage({
        kind: 'error',
        text:
          error instanceof Error
            ? error.message
            : 'Unable to connect to the service. Please try again.',
      })
    } finally {
      submitInProgress.current = false
      setIsSubmitting(false)
    }
  }

  function changeMode(nextMode: AuthMethod) {
    setMode(nextMode)
    setMessage(null)
    setPassword('')
    setConfirmPassword('')
  }

  return (
    <main className="login-page">
      <div className="ambient ambient-one" aria-hidden="true" />
      <div className="ambient ambient-two" aria-hidden="true" />

      <section className="login-layout" aria-label="DeUnic account">
        <aside className="welcome-panel">
          <a className="brand" href="#" aria-label="DeUnic home page">
            <span className="brand-mark">
              <Sparkles size={21} strokeWidth={2.2} />
            </span>
            <span>DeUnic</span>
          </a>

          <div className="welcome-copy">
            <span className="eyebrow">
              <span className="eyebrow-dot" />
              Your desktop companion
            </span>
            <h1>
              All your work
              <br />
              <span>in one place.</span>
            </h1>
            <p>
              Sign in securely to get started with your work. Your account
              details are kept safely on your own device.
            </p>
          </div>

          <div className="security-note">
            <span className="security-icon">
              <ShieldCheck size={19} />
            </span>
            <div>
              <strong>Your data, on your device</strong>
              <span>SQLite database · Encrypted passwords</span>
            </div>
          </div>

          <span className="welcome-decoration decoration-top" aria-hidden="true" />
          <span className="welcome-decoration decoration-bottom" aria-hidden="true" />
        </aside>

        <section className="form-panel">
          <div className="mobile-brand">
            <span className="brand-mark">
              <Sparkles size={19} strokeWidth={2.2} />
            </span>
            <span>DeUnic</span>
          </div>

          <div className="form-heading">
            <span className="form-icon">
              <LockKeyhole size={20} />
            </span>
            <h2>{mode === 'login' ? 'Welcome!' : "Let's create a new account"}</h2>
            <p>
              {mode === 'login'
                ? 'Enter your details to sign in to your account.'
                : 'Create your account in a minute.'}
            </p>
          </div>

          <div className="mode-switch" role="tablist" aria-label="Sign-in type">
            <button
              aria-selected={mode === 'login'}
              className={mode === 'login' ? 'mode-tab active' : 'mode-tab'}
              onClick={() => changeMode('login')}
              role="tab"
              type="button"
            >
              Sign in
            </button>
            <button
              aria-selected={mode === 'register'}
              className={mode === 'register' ? 'mode-tab active' : 'mode-tab'}
              onClick={() => changeMode('register')}
              role="tab"
              type="button"
            >
              Create account
            </button>
          </div>

          <form className="auth-form" onSubmit={handleSubmit}>
            <label className="field-label" htmlFor="email">
              Email address
            </label>
            <div className="input-wrap">
              <input
                autoComplete="email"
                id="email"
                name="email"
                onChange={(event) => setEmail(event.target.value)}
                placeholder="name@example.com"
                required
                type="email"
                value={email}
              />
            </div>

            <div className="password-label-row">
              <label className="field-label" htmlFor="password">
                Password
              </label>
              {mode === 'login' && (
                <span className="field-hint">Minimum 8 characters</span>
              )}
            </div>
            <div className="input-wrap password-wrap">
              <input
                autoComplete={
                  mode === 'login' ? 'current-password' : 'new-password'
                }
                id="password"
                minLength={8}
                name="password"
                onChange={(event) => setPassword(event.target.value)}
                placeholder="Your password"
                required
                type={showPassword ? 'text' : 'password'}
                value={password}
              />
              <button
                aria-label={showPassword ? 'Hide password' : 'Show password'}
                className="password-toggle"
                onClick={() => setShowPassword((visible) => !visible)}
                type="button"
              >
                {showPassword ? <EyeOff size={18} /> : <Eye size={18} />}
              </button>
            </div>

            {mode === 'register' && (
              <>
                <label className="field-label confirm-label" htmlFor="confirm">
                  Re-enter password
                </label>
                <div className="input-wrap">
                  <input
                    autoComplete="new-password"
                    id="confirm"
                    minLength={8}
                    onChange={(event) => setConfirmPassword(event.target.value)}
                    placeholder="Type your password again"
                    required
                    type={showPassword ? 'text' : 'password'}
                    value={confirmPassword}
                  />
                </div>
              </>
            )}

            {message && (
              <div
                aria-live="polite"
                className={`feedback feedback-${message.kind}`}
                role="status"
              >
                {message.kind === 'success' && <CheckCircle2 size={18} />}
                <span>{message.text}</span>
              </div>
            )}

            <button className="submit-button" disabled={isSubmitting} type="submit">
              <span>
                {isSubmitting
                  ? 'Please wait...'
                  : mode === 'login'
                    ? 'Sign in'
                    : 'Create account'}
              </span>
              {!isSubmitting && <ArrowRight size={18} />}
              {isSubmitting && <span className="loading-spinner" />}
            </button>
          </form>

          <div className="local-data-note">
            <Database size={15} />
            <span>Your information never leaves this device.</span>
          </div>
        </section>
      </section>
    </main>
  )
}

export default App