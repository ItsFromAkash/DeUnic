import { useCallback } from 'react'
import { useAppState, useAppDispatch } from '@/presentation/context/hooks'
import { useAccountRepository } from '@/presentation/context/hooks'

export function useAccount() {
  const { accountEmail, accountOpen } = useAppState()
  const dispatch = useAppDispatch()
  const accountRepository = useAccountRepository()

  const openAccount = useCallback(() => {
    dispatch({ type: 'SET_ACCOUNT_OPEN', payload: true })
  }, [dispatch])

  const closeAccount = useCallback(() => {
    dispatch({ type: 'SET_ACCOUNT_OPEN', payload: false })
  }, [dispatch])

  const signIn = useCallback(
    async (email: string, password: string) => {
      try {
        const result = await accountRepository.authenticate('login', email.trim(), password)
        if (result.success) {
          accountRepository.storeEmail(email.trim())
          dispatch({ type: 'SET_ACCOUNT_EMAIL', payload: email.trim() })
          dispatch({ type: 'SET_ACCOUNT_OPEN', payload: false })
          return true
        }
        return false
      } catch {
        return false
      }
    },
    [accountRepository, dispatch],
  )

  const register = useCallback(
    async (email: string, password: string) => {
      try {
        const result = await accountRepository.authenticate('register', email.trim(), password)
        if (result.success) {
          accountRepository.storeEmail(email.trim())
          dispatch({ type: 'SET_ACCOUNT_EMAIL', payload: email.trim() })
          dispatch({ type: 'SET_ACCOUNT_OPEN', payload: false })
          return true
        }
        return false
      } catch {
        return false
      }
    },
    [accountRepository, dispatch],
  )

  const signOut = useCallback(() => {
    accountRepository.clearEmail()
    dispatch({ type: 'SET_ACCOUNT_EMAIL', payload: '' })
    dispatch({ type: 'SET_ACCOUNT_OPEN', payload: false })
  }, [accountRepository, dispatch])

  const loadStoredEmail = useCallback(() => {
    const email = accountRepository.getStoredEmail()
    if (email) {
      dispatch({ type: 'SET_ACCOUNT_EMAIL', payload: email })
    }
  }, [accountRepository, dispatch])

  return {
    accountEmail,
    accountOpen,
    openAccount,
    closeAccount,
    signIn,
    register,
    signOut,
    loadStoredEmail,
  }
}