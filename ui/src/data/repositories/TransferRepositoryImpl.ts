import type { TransferRepository } from '@/domain/repositories'
import { Transfer } from '@/domain/entities'
import {
  listNativeTransfers,
  sendNativeFiles,
  cancelNativeTransfer,
  retryNativeTransfer,
  dismissNativeTransfer,
  clearFinishedNativeTransfers,
} from '@/data/bridge/nativeBridge'

export class TransferRepositoryImpl implements TransferRepository {
  async listTransfers(): Promise<Transfer[]> {
    const transfers = await listNativeTransfers()
    return transfers.map(Transfer.fromTransferProgressInfo)
  }

  async sendFiles(paths: string[], deviceIds: string[]): Promise<string[]> {
    return sendNativeFiles(paths, deviceIds)
  }

  async cancelTransfer(transferId: string): Promise<boolean> {
    return cancelNativeTransfer(transferId)
  }

  async retryTransfer(transferId: string): Promise<boolean> {
    return retryNativeTransfer(transferId)
  }

  async dismissTransfer(transferId: string): Promise<boolean> {
    return dismissNativeTransfer(transferId)
  }

  async clearFinishedTransfers(): Promise<number> {
    return clearFinishedNativeTransfers()
  }
}