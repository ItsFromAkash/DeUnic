import { Transfer } from '../entities'

export interface TransferRepository {
  listTransfers(): Promise<Transfer[]>
  sendFiles(paths: string[], deviceIds: string[]): Promise<string[]>
  cancelTransfer(transferId: string): Promise<boolean>
  retryTransfer(transferId: string): Promise<boolean>
  dismissTransfer(transferId: string): Promise<boolean>
  clearFinishedTransfers(): Promise<number>
}