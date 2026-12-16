import type { AccountRepository } from '@/domain/repositories'
import { requestAuthentication, type AuthMethod, type AuthReply } from '@/data/bridge/nativeBridge'

const ACCOUNT_STORAGE_KEY = 'deunic.accountEmail'

export class AccountRepositoryImpl implements AccountRepository {
  async authenticate(method: AuthMethod, email: string, password: string): Promise<AuthReply> {
    return requestAuthentication(method, email, password)
  }

  getStoredEmail(): string {
    try {
      return window.localStorage.getItem(ACCOUNT_STORAGE_KEY) ?? ''
    } catch {
      return ''
    }
  }

  storeEmail(email: string): void {
    try {
      if (email) window.localStorage.setItem(ACCOUNT_STORAGE_KEY, email)
      else window.localStorage.removeItem(ACCOUNT_STORAGE_KEY)
    } catch {
      // DOM storage may be unavailable (e.g. Android WebView)
    }
  }

  clearEmail(): void {
    try {
      window.localStorage.removeItem(ACCOUNT_STORAGE_KEY)
    } catch {
      // DOM storage may be unavailable
    }
  }
}