import { PairingRequest } from '../entities'
import { IncomingOffer } from '../entities'

export interface PairingRepository {
  requestPairing(deviceId: string): Promise<boolean>
  respondPairing(incomingId: string, accept: boolean): Promise<void>
  listIncomingPairings(): Promise<PairingRequest[]>
}

export interface IncomingOfferRepository {
  listIncomingOffers(): Promise<IncomingOffer[]>
  respondIncoming(incomingId: string, accept: boolean): Promise<void>
}