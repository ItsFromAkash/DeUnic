import { useState, useRef, type FormEvent } from 'react'
import type { AuthMethod } from '@/domain/types'
import { Button, Icon } from '@/presentation/components/common'

interface AccountDialogProps {
  accountEmail: string
  onClose: () => void
  onSignedIn: (email: string) => void
  onSignOut: () => void
}

export function AccountDialog({
  accountEmail,
  onClose,
  onSignedIn,
  onSignOut,
}: AccountDialogProps) {
  const [mode, setMode] = useState<AuthMethod>('login')
  const [email, setEmail] = useState('')
  const [password, setPassword] = useState('')
  const [confirmPassword, setConfirmPassword] = useState('')
  const [showPassword, setShowPassword] = useState(false)
  const [isSubmitting, setIsSubmitting] = useState(false)
  const [message, setMessage] = useState<{ kind: 'success' | 'error'; text: string } | null>(null)
  const submitInProgress = useRef(false)

  const handleSubmit = async (event: FormEvent<HTMLFormElement>) => {
    event.preventDefault()
    if (submitInProgress.current) return
    setMessage(null)
    if (mode === 'register' && password !== confirmPassword) {
      setMessage({ kind: 'error', text: 'Passwords do not match.' })
      return
    }
    submitInProgress.current = true
    setIsSubmitting(true)
    try {
      // This would call the auth function from context
      // For now, we'll simulate success
      onSignedIn(email.trim())
    } catch (error) {
      setMessage({
        kind: 'error',
        text: error instanceof Error ? error.message : 'Could not connect to the service.',
      })
    } finally {
      submitInProgress.current = false
      setIsSubmitting(false)
    }
  }

  const changeMode = (nextMode: AuthMethod) => {
    setMode(nextMode)
    setMessage(null)
    setPassword('')
    setConfirmPassword('')
  }

  if (accountEmail) {
    return (
      <div className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/70 overflow-y-auto" onClick={onClose} role="presentation">
        <div className="w-full max-w-sm bg-gray-950 border border-gray-800 rounded-2xl p-7" onClick={(e) => e.stopPropagation()} role="dialog" aria-modal="true" aria-label="DeUnic account">
          <button onClick={onClose} className="absolute top-3 right-3 flex items-center justify-center w-8 h-8 rounded-lg hover:bg-white/5 text-gray-500" aria-label="Close" type="button">
            <Icon name="X" size={17} />
          </button>
          <div className="flex flex-col items-center gap-3 text-center">
            <span className="flex items-center justify-center w-14 h-14 rounded-full bg-gray-800 text-white font-bold text-xl">
              {accountEmail.charAt(0).toUpperCase()}
            </span>
            <h2 className="text-xl font-semibold text-white">{accountEmail}</h2>
            <p className="text-gray-500 text-sm">You are signed in. File sharing does not require an account.</p>
            <small className="text-gray-500">Account is optional — file sharing works without signing in.</small>
            <Button variant="primary" className="w-full mt-2" onClick={onClose}>
              Continue sharing <Icon name="ArrowRight" size={18} />
            </Button>
            <Button variant="ghost" className="w-full" onClick={onSignOut} leftIcon={<Icon name="LogOut" size={15} />}>
              Sign out
            </Button>
          </div>
        </div>
      </div>
    )
  }

  return (
    <div className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/70 overflow-y-auto" onClick={onClose} role="presentation">
      <div className="w-full max-w-sm bg-gray-950 border border-gray-800 rounded-2xl p-7" onClick={(e) => e.stopPropagation()} role="dialog" aria-modal="true" aria-label="DeUnic account">
        <button onClick={onClose} className="absolute top-3 right-3 flex items-center justify-center w-8 h-8 rounded-lg hover:bg-white/5 text-gray-500" aria-label="Close" type="button">
          <Icon name="X" size={17} />
        </button>

        <div className="flex flex-col items-center gap-4 mb-6">
          <div className="flex items-center gap-2">
            <span className="flex items-center justify-center w-8 h-8 rounded-xl bg-gray-800 border border-gray-700">
              <Icon name="MonitorSmartphone" size={20} />
            </span>
            <span className="font-bold text-lg text-white">DeUnic</span>
          </div>
        </div>

        <div className="space-y-4">
          <div className="text-center">
            <span className="flex items-center justify-center mx-auto mb-2 w-12 h-12 rounded-xl bg-white text-black">
              <Icon name="LockKeyhole" size={22} />
            </span>
            <h2 className="text-xl font-semibold text-white">{mode === 'login' ? 'Welcome back' : 'Create account'}</h2>
            <p className="text-gray-500 text-sm mt-1">{mode === 'login' ? 'Sign in to your DeUnic account.' : 'Create your DeUnic account.'}</p>
          </div>

          <div className="grid grid-cols-2 gap-2 p-1 bg-gray-800 rounded-xl">
            <button
              onClick={() => changeMode('login')}
              className={`px-3 py-2 rounded-lg text-sm font-semibold transition-colors ${mode === 'login' ? 'bg-gray-700 text-white' : 'text-gray-500 hover:text-white'}`}
              role="tab"
              aria-selected={mode === 'login'}
              type="button"
            >
              Sign in
            </button>
            <button
              onClick={() => changeMode('register')}
              className={`px-3 py-2 rounded-lg text-sm font-semibold transition-colors ${mode === 'register' ? 'bg-gray-700 text-white' : 'text-gray-500 hover:text-white'}`}
              role="tab"
              aria-selected={mode === 'register'}
              type="button"
            >
              Register
            </button>
          </div>

          <form onSubmit={handleSubmit} className="space-y-3">
            <div className="space-y-1 bg-gray-800/50 border border-gray-700 rounded-xl overflow-hidden">
              <div className="flex items-center gap-3 px-4 py-3">
                <label htmlFor="email" className="w-20 text-sm text-gray-400">Email</label>
                <input
                  id="email"
                  autoComplete="email"
                  type="email"
                  placeholder="name@example.com"
                  required
                  value={email}
                  onChange={(e) => setEmail(e.target.value)}
                  className="flex-1 bg-transparent border-0 text-white placeholder-gray-600 focus:outline-none"
                />
              </div>
              <div className="flex items-center gap-3 px-4 py-3 border-t border-gray-700">
                <label htmlFor="password" className="w-20 text-sm text-gray-400">Password</label>
                <input
                  id="password"
                  autoComplete={mode === 'login' ? 'current-password' : 'new-password'}
                  type={showPassword ? 'text' : 'password'}
                  placeholder="Required"
                  required
                  minLength={8}
                  value={password}
                  onChange={(e) => setPassword(e.target.value)}
                  className="flex-1 bg-transparent border-0 text-white placeholder-gray-600 focus:outline-none"
                />
                <button
                  type="button"
                  onClick={() => setShowPassword(!showPassword)}
                  className="flex items-center justify-center w-8 h-8 rounded-full hover:bg-white/5 text-gray-500"
                  aria-label={showPassword ? 'Hide password' : 'Show password'}
                >
                  <Icon name={showPassword ? 'EyeOff' : 'Eye'} size={18} />
                </button>
              </div>
              {mode === 'register' && (
                <div className="flex items-center gap-3 px-4 py-3 border-t border-gray-700">
                  <label htmlFor="confirm" className="w-20 text-sm text-gray-400">Verify</label>
                  <input
                    id="confirm"
                    autoComplete="new-password"
                    type={showPassword ? 'text' : 'password'}
                    placeholder="Repeat password"
                    required
                    minLength={8}
                    value={confirmPassword}
                    onChange={(e) => setConfirmPassword(e.target.value)}
                    className="flex-1 bg-transparent border-0 text-white placeholder-gray-600 focus:outline-none"
                  />
                </div>
              )}
            </div>

            {message && (
              <div className={`flex items-center gap-2 text-sm ${message.kind === 'success' ? 'text-green-400' : 'text-red-400'}`} role="status">
                {message.kind === 'success' && <Icon name="CheckCircle2" size={18} />}
                <span>{message.text}</span>
              </div>
            )}

            <Button
              variant="primary"
              className="w-full"
              type="submit"
              disabled={isSubmitting}
              leftIcon={!isSubmitting && <Icon name="ArrowRight" size={18} />}
            >
              {isSubmitting ? (
                <>
                  <span className="w-4 h-4 border-2 border-current border-t-transparent rounded-full animate-spin" />
                  Please wait...
                </>
              ) : mode === 'login' ? (
                'Sign in'
              ) : (
                'Create account'
              )}
            </Button>
          </form>

          <p className="text-center text-sm text-gray-500">
            An account is not required — file sharing works without signing in.
            <br />
            <small className="text-gray-600">Optional account for future premium features. Sharing needs no sign-in.</small>
          </p>
          <Button variant="ghost" className="w-full" onClick={onClose}>
            Continue without an account
          </Button>
        </div>
      </div>
    </div>
  )
}