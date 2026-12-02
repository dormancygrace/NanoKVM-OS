import axios, { AxiosInstance, AxiosRequestConfig } from 'axios';

import { notifyAuthExpired, notifyPasswordChangeRequired } from '@/lib/auth-events.ts';
import { recentAuthRequiredCode, requestRecheck } from '@/lib/recheck.ts';
import { isHandledRequestError, passwordChangeRequiredCode } from '@/lib/request-error.ts';
import { getBaseUrl } from '@/lib/service.ts';

declare module 'axios' {
  interface AxiosRequestConfig {
    // Suppress diagnostics containing credentials or signed URLs in request data.
    sensitive?: boolean;
    // Set on the repeat after a password confirmation: it is asked once.
    rechecked?: boolean;
  }
}

export type ApiResponse<T = unknown> = {
  code: number;
  msg: string;
  data: T;
};

class Http {
  private instance: AxiosInstance;

  constructor() {
    const baseURL = getBaseUrl('http');
    const withCredentials = (import.meta.env.VITE_WITH_CREDENTIALS as string) !== 'false';

    this.instance = axios.create({
      baseURL,
      withCredentials,
      timeout: 60 * 1000
    });

    this.setInterceptors();
  }

  private setInterceptors() {
    this.instance.interceptors.request.use((config) => {
      // JSON is what every route answers with, except where the caller asks
      // for the thing itself (a picture, a file): such a request reads its
      // answer as a blob and says what it accepts.
      if (config.headers && config.responseType !== 'blob') {
        config.headers.Accept = 'application/json';
      }

      return config;
    });

    this.instance.interceptors.response.use(
      (response) => {
        return response.data;
      },
      async (error) => {
        // A request that reads its answer as a blob gets the device's JSON
        // error as a blob too: read here, so that the codes below (a password
        // to confirm, a forced password change) are seen for it as well. A
        // successful answer stays the bytes it is.
        const body: unknown = error.response?.data;
        if (body instanceof Blob) {
          try {
            error.response.data = JSON.parse(await body.text());
          } catch {
            // not JSON: nothing to read codes from
          }
        }
        // Aborts, session expiry and the password redirect are expected.
        if (!isHandledRequestError(error) && !error.config?.sensitive) console.log(error);
        const code = error.response?.status;
        if (
          code === 403 &&
          error.response?.data?.code === recentAuthRequiredCode &&
          error.config &&
          !error.config.rechecked
        ) {
          // An action that acts as root: confirm the password, then repeat.
          return requestRecheck().then((confirmed) =>
            confirmed
              ? this.instance.request({ ...error.config, rechecked: true })
              : Promise.reject(error)
          );
        }
        if (code === 401) {
          notifyAuthExpired();
        } else if (code === 403 && error.response?.data?.code === passwordChangeRequiredCode) {
          // Let the route guard show the forced change, so the page knows
          // why it opened and Cancel cannot lead back here in a loop.
          notifyPasswordChangeRequired();
        }
        return Promise.reject(error);
      }
    );
  }

  public get<T = unknown>(url: string, params?: Record<string, unknown>): Promise<ApiResponse<T>> {
    return this.instance.request<unknown, ApiResponse<T>, unknown>({
      method: 'get',
      url,
      params
    });
  }

  public post<T = unknown>(
    url: string,
    data?: unknown,
    config?: AxiosRequestConfig<unknown>
  ): Promise<ApiResponse<T>> {
    return this.instance.request<unknown, ApiResponse<T>, unknown>({
      method: 'post',
      url,
      data,
      ...config
    });
  }

  public delete<T = unknown>(url: string, data?: unknown): Promise<ApiResponse<T>> {
    return this.instance.request<unknown, ApiResponse<T>, unknown>({
      method: 'delete',
      url,
      data
    });
  }

  public request(config: AxiosRequestConfig<unknown> & { responseType: 'blob' }): Promise<Blob>;
  public request<T = unknown>(config: AxiosRequestConfig<unknown>): Promise<ApiResponse<T>>;
  public request(config: AxiosRequestConfig<unknown>): Promise<unknown> {
    return this.instance.request(config);
  }
}

export const http = new Http();
