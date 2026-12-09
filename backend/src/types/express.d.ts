import "express";

declare global {
  namespace Express {
    interface Request {
      user: {
        id: number;
        username: string;
        displayName: string;
        bio: string | null;
        avatarUrl: string | null;
        sid: string;
      };
    }
  }
}

export {};
