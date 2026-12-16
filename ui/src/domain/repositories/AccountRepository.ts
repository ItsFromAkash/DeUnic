import type { AuthMethod, AuthReply } from '../types'

export interface AccountRepository {
  authenticate(method: AuthMethod, email: string, password: string): Promise<AuthReply>
  getStoredEmail(): string
  storeEmail(email: string): void
  clearEmail(): void
}